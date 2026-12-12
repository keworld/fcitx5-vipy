#include "vietnamese_phonology.hpp"
#include "tone_tables.hpp"
#include "unicode.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace vipy::vietnamese {

using unicode::fromUtf8;
using unicode::nfc;
using unicode::nfd;
using unicode::toUtf8;
using U32 = std::u32string;

namespace {

// ===== Bảng dữ liệu gốc (giữ nguyên nội dung, sẽ được sort 1 lần khi khởi tạo) =====
const std::vector<U32> onsetsRaw = {
    U"b", U"c", U"d", U"đ", U"g", U"h", U"k", U"l", U"m", U"n",
    U"q", U"r", U"s", U"t", U"v", U"x", U"ch", U"gh", U"gi",
    U"kh", U"nh", U"ng", U"ph", U"qu", U"th", U"tr", U"ngh"
};

const std::vector<U32> finalsRaw = {
    U"c", U"m", U"n", U"p", U"t", U"ch", U"nh", U"ng"
};

const std::vector<U32> vowelsRaw = {
    U"a", U"ă", U"â", U"e", U"ê", U"i", U"o", U"ô", U"ơ", U"u", U"ư", U"y",
    U"ai", U"ao", U"au", U"ay", U"âu", U"ây", U"eo", U"ia", U"iê", U"iu",
    U"oa", U"oă", U"oe", U"oi", U"ôi", U"ơi", U"ua", U"uâ", U"uơ", U"uô",
    U"ui", U"uy", U"ưa", U"ươ", U"ưi", U"ưu", U"uê", U"yê", U"êu",
    U"iêu", U"oai", U"oao", U"oay", U"oeo", U"uai", U"uay", U"uây", U"uôi",
    U"uyu", U"uyê", U"ươi", U"ươu", U"yêu"
};

// ===== Tiện ích chuẩn hóa (giữ nguyên như bản gốc) =====

U32 stripCombining(const U32 &s) {
    // Mọi code point ASCII đều có combining class 0, nên với đầu vào thuần ASCII
    // thì NFD là hàm nhận dạng và không có dấu tổ hợp nào để lọc: chuỗi gốc đã là
    // kết quả. Trả về `s` tránh cả lượt NFD lẫn lần cấp phát lại.
    bool ascii = true;
    for (char32_t cp : s) {
        if (cp >= 0x80) {
            ascii = false;
            break;
        }
    }
    if (ascii) {
        return s;
    }

    U32 out;
    for (char32_t cp : nfd(s)) {
        if (!unicode::isCombining(cp)) {
            out.push_back(cp);
        }
    }
    return out;
}

// F-15 contract: bare32() consumes an ALREADY lowercased/normalized U32 buffer.
// It intentionally reuses the caller's representation (N020) instead of going
// back through UTF-8/ICU; do not merge it with lowerBare().
U32 bare32(const U32 &s) {
    U32 out = stripCombining(s);
    for (auto &cp : out) {
        if (cp == U'đ') cp = U'd';
        else if (cp == U'Đ') cp = U'D';
    }
    return out;
}

// F-15 contract: lowerBare() fuses lower + NFD + combining removal + đ->d in a
// single ICU pass over UTF-8 input (N016). Keep this path separate from bare32()
// so canGrow() retains its measured allocation-free comparisons.
U32 lowerBare(const std::string &s) {
    icu::UnicodeString input = icu::UnicodeString::fromUTF8(s);
    input.toLower();

    UErrorCode status = U_ZERO_ERROR;
    const auto *normalizer = icu::Normalizer2::getNFDInstance(status);
    icu::UnicodeString decomposed;
    normalizer->normalize(input, decomposed, status);

    U32 out;
    out.reserve(static_cast<size_t>(decomposed.countChar32()));
    for (int32_t i = 0; i < decomposed.length();) {
        const UChar32 cp = decomposed.char32At(i);
        i += U16_LENGTH(cp);
        if (unicode::isCombining(cp)) {
            continue;
        }
        out.push_back(cp == U'đ' ? U'd' : static_cast<char32_t>(cp));
    }
    return out;
}

// ===== Bảng tối ưu: tính MỘT LẦN duy nhất khi chương trình khởi động =====
//
// - onsets / finals / vowels: bản ĐÃ SORT để tra cứu bằng binary search.
// - bareVowels: bare32() của từng vowel, precomputed để không phải gọi
//   NFD + lọc combining + encode UTF-8 lặp lại 55 lần mỗi phím.
// - tripleVowelSet: unordered_set thay cho std::set<U32> (red-black tree).
//
// Toàn bộ chỉ là precompute dữ liệu tĩnh — logic và hành vi không đổi.
struct StaticTables {
    std::vector<U32> onsets;       // sorted
    std::vector<U32> finals;       // sorted
    std::vector<U32> vowels;       // sorted
    std::vector<U32> bareVowels;   // bare32 của vowels (cùng thứ tự)
    std::unordered_set<U32> tripleVowelSet;

    StaticTables() {
        onsets = onsetsRaw;
        finals = finalsRaw;
        vowels = vowelsRaw;

        std::sort(onsets.begin(), onsets.end());
        std::sort(finals.begin(), finals.end());
        std::sort(vowels.begin(), vowels.end());

        bareVowels.reserve(vowels.size());
        for (const U32 &v : vowels) {
            bareVowels.push_back(bare32(v));
        }

        // Giữ nguyên danh sách triple vowels như bản gốc
        // Bổ sung "oet" để nhận diện các từ như "toét", "khoét".
        for (const char32_t *v : {U"iêu", U"oai", U"oao", U"oay", U"oeo", U"oet",
                                  U"uai", U"uay", U"uây", U"uôi", U"uyu",
                                  U"uyê", U"ươi", U"ươu", U"yêu"}) {
            tripleVowelSet.emplace(v);
        }
    }
};

const StaticTables &tables() {
    static const StaticTables t;
    return t;
}

const std::vector<U32> &onsets = tables().onsets;
const std::vector<U32> &finals = tables().finals;
const std::vector<U32> &vowels = tables().vowels;

const std::set<char32_t> plain = {
    U'a', U'e', U'i', U'o', U'u', U'y'
};

// F-01: single source of truth for NFD combining tone marks.
constexpr const auto &tones = tone_tables::nfdCombining;

const std::array<char32_t, 3> markCombining = {
    U'\u0306', U'\u0302', U'\u031b'
};

// ===== Tra cứu tối ưu =====

// binary_search thay cho std::find tuyến tính. Yêu cầu list đã sort
// (đảm bảo bởi StaticTables).
bool in(const U32 &s, const std::vector<U32> &sortedList) {
    return std::binary_search(sortedList.begin(), sortedList.end(), s);
}

// lower_bound trên comparator "prefix bị cắt ngắn" thay vì quét toàn bộ list.
// Hành vi tương đương bản gốc: tồn tại v sao cho v có prefix s.
bool prefixOf(const U32 &s, const std::vector<U32> &sortedList) {
    if (s.empty()) {
        return false;
    }
    auto it = std::lower_bound(
        sortedList.begin(), sortedList.end(), s,
        [](const U32 &v, const U32 &p) {
            const size_t n = std::min(v.size(), p.size());
            return v.substr(0, n) < p;
        });
    return it != sortedList.end() && it->rfind(s, 0) == 0;
}

bool startsWith(std::u32string_view value, std::u32string_view prefix) {
    return value.size() >= prefix.size() &&
           value.compare(0, prefix.size(), prefix) == 0;
}

bool isNucleusPrefixBare(std::u32string_view s) {
    if (s.empty()) {
        return false;
    }
    for (const U32 &vowel : tables().bareVowels) {
        if (startsWith(vowel, s)) {
            return true;
        }
    }
    return false;
}

bool isVowelBare(std::u32string_view s) {
    const auto &bareVowels = tables().bareVowels;
    return std::any_of(bareVowels.begin(), bareVowels.end(),
                       [s](const U32 &vowel) { return vowel == s; });
}

bool isRhymePrefixBare(std::u32string_view s) {
    if (isNucleusPrefixBare(s)) {
        return true;
    }

    for (size_t i = 1; i < s.size(); ++i) {
        const auto vowel = s.substr(0, i);
        const auto final = s.substr(i);
        // "oe" behaves like oa/ua/uy as a two-vowel nucleus that can take a final
        // consonant (toét, khoét, loét...), so it must be accepted here.
        // "ue" (uê) also takes finals in rare words: khuếch, nguệch, huênh, tuềnh.
        const bool nucleusOk = isVowelBare(vowel)
            ? (vowel.size() == 1 || vowel == U"ie" ||
               vowel == U"uo" || vowel == U"oa" ||
               vowel == U"oe" || vowel == U"ua" ||
               vowel == U"ue" || vowel == U"uy" ||
               vowel == U"uye" || vowel == U"ye")
            : isNucleusPrefixBare(vowel);
        if (nucleusOk &&
            std::any_of(finals.begin(), finals.end(),
                        [final](const U32 &ending) {
                            return startsWith(ending, final);
                        })) {
            return true;
        }
    }
    return false;
}

U32 lower(const std::string &s) {
    return fromUtf8(unicode::lower(s));
}

U32 bareVowel32(const U32 &s) {
    return stripCombining(s);
}

U32 onsetOf(const U32 &bare) {
    for (int n : {3, 2, 1}) {
        if (n <= static_cast<int>(bare.size())) {
            U32 sub = bare.substr(0, n);
            if (in(sub, onsets)) {
                return sub;
            }
        }
    }
    return {};
}

U32 finalOf(const U32 &rest) {
    for (int n : {2, 1}) {
        if (n <= static_cast<int>(rest.size())) {
            U32 sub = rest.substr(rest.size() - n);
            if (in(sub, finals)) {
                return sub;
            }
        }
    }
    return {};
}

std::string restoreCase(const std::string &original, const std::string &result) {
    U32 src = fromUtf8(original);
    U32 dst = fromUtf8(result);

    for (size_t i = 0; i < dst.size() && i < src.size(); ++i) {
        if (unicode::isUpper(src[i])) {
            dst[i] = fromUtf8(unicode::upper(toUtf8(U32{dst[i]})))[0];
        }
    }
    return toUtf8(dst);
}

} // namespace anonymous

std::string VietnamesePhonology::bare(const std::string &s) const {
    return toUtf8(bare32(fromUtf8(nfc(s))));
}

std::string VietnamesePhonology::stripTone(const std::string &s) const {
    U32 out;
    for (char32_t cp : nfd(s)) {
        if (std::find(tones.begin(), tones.end(), cp) == tones.end()) {
            out.push_back(cp);
        }
    }
    return toUtf8(unicode::normalize(out, false));
}

std::string VietnamesePhonology::stripMark(const std::string &s, int mark) const {
    if (mark == 4) {
        std::string out = s;
        size_t p;
        while ((p = out.find("đ")) != std::string::npos) out.replace(p, 2, "d");
        while ((p = out.find("Đ")) != std::string::npos) out.replace(p, 2, "D");
        return out;
    }

    if (mark < 1 || mark > 3) {
        return s;
    }

    U32 out;
    for (char32_t cp : nfd(s)) {
        if (cp != markCombining[mark - 1]) {
            out.push_back(cp);
        }
    }
    return nfc(toUtf8(out));
}

std::string VietnamesePhonology::getFinalConsonant(const std::string &s) const {
    auto b = lowerBare(s);
    auto onset = onsetOf(b);
    return toUtf8(finalOf(b.substr(onset.size())));
}

bool VietnamesePhonology::isOnsetPrefix(const std::string &s) const {
    return prefixOf(lower(s), onsets);
}

bool VietnamesePhonology::isRhymePrefix(const std::string &s) const {
    auto x = bare32(lower(s));
    return isRhymePrefixBare(x);
}

bool VietnamesePhonology::isValidShape(const std::string &s) const {
    auto noTone = fromUtf8(unicode::lower(stripTone(s)));
    auto b = bare32(noTone);

    if (b.empty()) return false;

    auto onset = onsetOf(b);
    auto rest = b.substr(onset.size());

    // Fix: Xử lý ngoại lệ cho "gi" (và "gì", "gỉ" ...)
    // Khi onset nhận diện toàn bộ chữ là "gi" và không còn phần vần, nó vẫn là từ hợp lệ.
    if (rest.empty()) {
        return b == U"gi";
    }

    auto final = finalOf(rest);
    auto vb = rest.substr(0, rest.size() - final.size());

    if (vb.empty()) return false;

    auto vs = noTone.substr(onset.size(), vb.size());

    if (!in(vs, vowels)) return false;

    // Tối ưu: unordered_set thay cho std::set<U32>
    bool triple = tables().tripleVowelSet.count(vs) > 0;

    // Fix: Xử lý ngoại lệ cho "uyê"
    // "uyê" bắt buộc phải đi kèm âm cuối (n, t). Không bị giới hạn bởi luật cấm của nguyên âm ba.
    if (vs == U"uyê") {
        return !final.empty();
    }
    // Các nguyên âm ba khác không được có âm cuối.
    return !(triple && !final.empty());
}

bool VietnamesePhonology::canGrow(const std::string &s) const {
    auto b = lowerBare(s);
    size_t onsetLength = 0;
    const size_t maxOnsetLength = std::min<size_t>(3, b.size());

    for (size_t length = maxOnsetLength; length > 0 && onsetLength == 0;
         --length) {
        for (const U32 &onset : onsets) {
            if (onset.size() == length &&
                b.compare(0, length, onset) == 0) {
                onsetLength = length;
                break;
            }
        }
    }

    if (onsetLength == 0) {
        for (size_t length = maxOnsetLength; length > 0; --length) {
            const auto prefix = std::u32string_view(b).substr(0, length);
            const bool matches = std::any_of(
                onsets.begin(), onsets.end(),
                [prefix](const U32 &onset) { return startsWith(onset, prefix); });
            if (matches) {
                return length == b.size();
            }
        }
    }

    const auto rest = std::u32string_view(b).substr(onsetLength);
    return rest.empty() || isRhymePrefixBare(rest);
}

int VietnamesePhonology::wordTone(const std::string &s) const {
    for (char32_t cp : nfd(s)) {
        for (size_t i = 0; i < tones.size(); ++i) {
            if (cp == tones[i]) {
                return static_cast<int>(i) + 1;
            }
        }
    }
    return 0;
}

std::vector<int> VietnamesePhonology::wordMark(const std::string &s) const {
    std::vector<int> marks;
    auto x = unicode::lower(s);

    if (x.find("đ") != std::string::npos) {
        marks.push_back(4);
    }

    U32 clean;
    for (char32_t cp : nfd(x)) {
        if (std::find(tones.begin(), tones.end(), cp) == tones.end()) {
            clean.push_back(cp);
        }
    }

    auto c = nfc(toUtf8(clean));
    for (char32_t cp : fromUtf8(c)) {
        if (cp == U'ă' && std::find(marks.begin(), marks.end(), 1) == marks.end()) marks.push_back(1);
        if ((cp == U'â' || cp == U'ê' || cp == U'ô') && std::find(marks.begin(), marks.end(), 2) == marks.end()) marks.push_back(2);
        if ((cp == U'ơ' || cp == U'ư') && std::find(marks.begin(), marks.end(), 3) == marks.end()) marks.push_back(3);
    }

    if (marks.empty()) {
        return {0};
    }
    return marks;
}

int VietnamesePhonology::validToneIndex(const std::string &s) const {
    auto signedS = fromUtf8(nfc(s));
    auto b = bare32(signedS);
    auto onset = onsetOf(b);
    auto rest = b.substr(onset.size());
    auto final = finalOf(rest);
    auto vb = rest.substr(0, rest.size() - final.size());

    if (vb.empty()) {
        return onset == U"gi" ? 1 : -1;
    }

    auto vs = signedS.substr(onset.size(), vb.size());
    const int base = static_cast<int>(onset.size());

    if (onset.size() && onset.back() == U'q' && vb[0] == U'u') return base + 1;
    if (onset == U"gi" && vb[0] == U'i' && vb.size() > 1) return 1;
    if (vs.rfind(U"ươ", 0) == 0 || vs.rfind(U"uơ", 0) == 0) return base + 1;
    if (vs.rfind(U"ưa", 0) == 0) return base;

    for (size_t i = 0; i < vs.size(); ++i) {
        if (vs[i] == U'ă' || vs[i] == U'â' || vs[i] == U'ê' || vs[i] == U'ô' || vs[i] == U'ơ' || vs[i] == U'ư') {
            return base + static_cast<int>(i);
        }
    }

    int pos;
    if (final.empty()) {
        pos = std::max<int>(static_cast<int>(vb.size()) - 2, 0);
        if (modernStyle_) {
            // Modern style keeps the tone on the second vowel for the open
            // rhymes oa/oe/uy/ue/uo (oà, thuý, ...).
            if (vb == U"oa" || vb == U"oe" || vb == U"uy" ||
                vb == U"ue" || vb == U"uo") {
                pos = 1;
            }
        } else if (vb == U"oa" || vb == U"oe" || vb == U"uy") {
            // Standard style puts it on the first vowel (òa, thúy, ...).
            pos = 0;
        }
    } else {
        pos = static_cast<int>(vb.size()) - 1;
    }

    return base + pos;
}

std::string VietnamesePhonology::transformTone(const std::string &s, int tone) const {
    if (tone < 1 || tone > 5) return s;

    auto no = fromUtf8(stripTone(s));
    int idx;
    if (freeMarking_) {
        idx = validToneIndex(toUtf8(no));
    } else {
        // Without free tone marking bamboo only accepts a tone while the last
        // typed key is a vowel, and marks exactly that character.
        if (no.empty() || !plain.count(bare32({no.back()}).front())) {
            return s;
        }
        idx = static_cast<int>(no.size()) - 1;
    }

    if (idx < 0 || idx >= static_cast<int>(no.size()) || !plain.count(bare32({no[idx]}).front())) {
        return s;
    }

    U32 nfdChar = nfd(U32{no[idx]});
    nfdChar.push_back(tones[tone - 1]);
    no[idx] = fromUtf8(nfc(toUtf8(nfdChar)))[0];

    return toUtf8(no);
}

std::string VietnamesePhonology::placeTone(const std::string &s, int tone) const {
    return restoreCase(s, transformTone(unicode::lower(s), tone));
}

bool VietnamesePhonology::lastCharIsVowel(const std::string &s) const {
    auto cs = fromUtf8(unicode::lower(s));
    return !cs.empty() && plain.count(bare32({cs.back()}).front());
}


std::string VietnamesePhonology::transformMark(const std::string &s, int mark) const {
    if (mark < 1 || mark > 4) return s;
    if (mark == 4) return s.rfind("d", 0) == 0 ? "đ" + s.substr(1) : s;

    if (mark == 3) {
        // Chuỗi đã có đủ cả "ư" lẫn "ơ" liền kề ("ươ"): phím râu ở 'w'/'7' gõ
        // lại chỉ là phím 'ơ' trùng dấu, không được nhấc dấu (idempotent).
        auto cs = fromUtf8(unicode::lower(s));
        for (size_t i = 0; i + 1 < cs.size(); ++i) {
            if (cs[i] == U'ư' && cs[i + 1] == U'ơ') {
                return s;
            }
        }
    }

    int tone = wordTone(s);
    auto chars = bareVowel32(fromUtf8(unicode::lower(s)));

    for (size_t i = 0; i < chars.size(); ++i) {
        char32_t target = 0;

        if (mark == 1 && chars[i] == U'a') {
            target = U'ă';
        } else if (mark == 2 && (chars[i] == U'a' || chars[i] == U'e' || chars[i] == U'o')) {
            if (chars[i] == U'a') target = U'â';
            else if (chars[i] == U'e') target = U'ê';
            else target = U'ô';
        } else if (mark == 3 && (chars[i] == U'o' || chars[i] == U'u')) {
            if (chars[i] == U'u' && i + 1 < chars.size() && chars[i + 1] == U'o') {
                if (i + 2 < chars.size()) {
                    chars[i] = U'ư';
                    chars[i + 1] = U'ơ';
                    auto out = toUtf8(chars);
                    return tone ? placeTone(out, tone) : out;
                }
                continue;
            }
            target = chars[i] == U'o' ? U'ơ' : U'ư';
        }

        if (target) {
            chars[i] = target;
            auto out = toUtf8(chars);
            return tone ? placeTone(out, tone) : out;
        }
    }
    return s;
}

std::string VietnamesePhonology::placeMark(const std::string &s, int mark) const {
    return restoreCase(s, transformMark(unicode::lower(s), mark));
}

std::string VietnamesePhonology::reconstruction(const std::string &s) const {
    // Tái nhận diện dấu theo VỊ TRÍ của từng nguyên âm trong chuỗi đã ghép
    // (không dùng bare + set dấu), để phân biệt được hai cách đặt dấu mũ trên
    // cặp "uo": "nưo" (dấu mũ ở u) phải thành "nươ", còn "nuơ" (dấu mũ ở o)
    // là "uơ". Cách cũ dựa vào chuỗi bare nên gộp nhầm hai trường hợp thành
    // cùng một heuristic (chỉ đặt dấu ở nguyên âm cuối của "uo").
    auto clean = fromUtf8(unicode::lower(stripTone(s)));
    auto out = bare32(clean);
    const size_t n = std::min(clean.size(), out.size());
    for (size_t i = 0; i < n; ++i) {
        const char32_t c = clean[i];
        if (c == U'ư') {
            // Dấu mũ râu ở 'u' mà theo sau là 'o' nghĩa là nguyên âm đôi "ươ":
            // đặt thêm dấu mũ râu lên 'o' (không có vần "ưo" hợp lệ).
            out[i] = U'ư';
            if (i + 1 < n && clean[i + 1] == U'o') {
                out[i + 1] = U'ơ';
            }
        } else if (c == U'ơ') {
            if (i > 0 && clean[i - 1] == U'ư') {
                // "ươ" đã đủ cả hai dấu: giữ nguyên.
                out[i - 1] = U'ư';
                out[i] = U'ơ';
            } else if (i + 1 < n && i > 0 && clean[i - 1] == U'u') {
                // "uơ" + âm cuối ("nuơc") không phải vần hợp lệ: chuẩn hóa
                // về "ươ" ("nươc"). "uơ" đứng cuối ("thuơ") giữ nguyên.
                out[i - 1] = U'ư';
                out[i] = U'ơ';
            } else {
                out[i] = U'ơ';
            }
        } else if (c == U'ă') {
            out[i] = U'ă';
        } else if (c == U'â') {
            out[i] = U'â';
        } else if (c == U'ê') {
            out[i] = U'ê';
        } else if (c == U'ô') {
            out[i] = U'ô';
        } else if (c == U'đ') {
            out[i] = U'đ';
        }
    }
    // `out` là chuỗi đã ghép lại dấu mũ/râu nhưng CHƯA có thanh: đưa thẳng
    // vào transformTone() (validToneIndex cần nhìn thấy ư/ơ để đặt thanh đúng
    // nguyên âm), rồi khôi phục hoa/thường từ chuỗi gốc một lượt duy nhất.
    return restoreCase(s, transformTone(toUtf8(out), wordTone(s)));
}

bool VietnamesePhonology::hasVowel(const std::string &s) const {
    auto x = nfd(unicode::lower(s));
    for (char32_t c : x) {
        if (plain.count(c)) {
            return true;
        }
    }
    return false;
}

bool VietnamesePhonology::canPlaceMark(const std::string &s, int mark) const {
    if (s.empty()) return false;

    auto out = placeMark(unicode::lower(s), mark);
    if (out == unicode::lower(s)) return false;
    if (mark == 4) return true;

    return std::find(vowels.begin(), vowels.end(), fromUtf8(vowelOf(out))) != vowels.end();
}

std::string VietnamesePhonology::vowelOf(const std::string &s) const {
    auto b = bare32(fromUtf8(s));
    auto onset = onsetOf(b);
    auto rest = b.substr(onset.size());
    auto fin = finalOf(rest);
    auto signedS = fromUtf8(s);

    return toUtf8(signedS.substr(onset.size(), rest.size() - fin.size()));
}

std::vector<std::string> VietnamesePhonology::vowelComponents(const std::string &s) const {
    auto b = stripCombining(fromUtf8(unicode::lower(s)));
    std::vector<std::string> out;

    for (char32_t c : b) {
        if (plain.count(c)) {
            out.push_back(toUtf8({c}));
        }
    }
    return out;
}

int VietnamesePhonology::markPosition(const std::string &s, int mark) const {
    auto out = placeMark(s, mark);
    if (out == s) return -1;

    auto a = bareVowel32(fromUtf8(unicode::lower(s)));
    auto b = bareVowel32(fromUtf8(unicode::lower(out)));

    size_t min_size = std::min(a.size(), b.size());
    for (size_t i = 0; i < min_size; ++i) {
        if (a[i] != b[i]) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

} // namespace vipy::vietnamese
