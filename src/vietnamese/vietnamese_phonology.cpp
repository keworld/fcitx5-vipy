#include "vietnamese_phonology.hpp"
#include "unicode.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <string_view>

namespace vipy::vietnamese {

using unicode::fromUtf8;
using unicode::nfc;
using unicode::nfd;
using unicode::toUtf8;
using U32 = std::u32string;

namespace {

const std::vector<U32> onsets = {
    U"b", U"c", U"d", U"đ", U"g", U"h", U"k", U"l", U"m", U"n",
    U"p", U"q", U"r", U"s", U"t", U"v", U"x", U"ch", U"gh", U"gi",
    U"kh", U"nh", U"ng", U"ph", U"qu", U"th", U"tr", U"ngh"
};

const std::vector<U32> finals = {
    U"c", U"m", U"n", U"p", U"t", U"ch", U"nh", U"ng"
};

const std::vector<U32> vowels = {
    U"a", U"ă", U"â", U"e", U"ê", U"i", U"o", U"ô", U"ơ", U"u", U"ư", U"y",
    U"ai", U"ao", U"au", U"ay", U"âu", U"ây", U"eo", U"ia", U"iê", U"iu",
    U"oa", U"oă", U"oe", U"oi", U"ôi", U"ơi", U"ua", U"uâ", U"uơ", U"uô",
    U"ui", U"uy", U"ưa", U"ươ", U"ưi", U"ưu", U"uê", U"yê", U"êu",
    U"iêu", U"oai", U"oao", U"oay", U"oeo", U"uai", U"uay", U"uây", U"uôi",
    U"uyu", U"uyê", U"ươi", U"ươu", U"yêu"
};

const std::set<U32> tripleVowels = {
    U"iêu", U"oai", U"oao", U"oay", U"oeo", U"uai", U"uay", U"uây",
    U"uôi", U"uyu", U"uyê", U"ươi", U"ươu", U"yêu"
};

const std::set<char32_t> plain = {
    U'a', U'e', U'i', U'o', U'u', U'y'
};

const std::array<char32_t, 5> tones = {
    U'\u0301', U'\u0300', U'\u0309', U'\u0303', U'\u0323'
};

const std::array<char32_t, 3> markCombining = {
    U'\u0306', U'\u0302', U'\u031b'
};

bool in(const U32 &s, const std::vector<U32> &list) {
    return std::find(list.begin(), list.end(), s) != list.end();
}

bool prefixOf(const U32 &s, const std::vector<U32> &list) {
    if (s.empty()) {
        return false;
    }
    for (const U32 &v : list) {
        if (v.rfind(s, 0) == 0) {
            return true;
        }
    }
    return false;
}

U32 lower(const std::string &s) {
    return fromUtf8(unicode::lower(s));
}

U32 stripCombining(const U32 &s) {
    U32 out;
    for (char32_t cp : nfd(toUtf8(s))) {
        if (!unicode::isCombining(cp)) {
            out.push_back(cp);
        }
    }
    return out;
}

U32 bare32(const U32 &s) {
    U32 out = stripCombining(s);
    for (auto &cp : out) {
        if (cp == U'đ') cp = U'd';
        else if (cp == U'Đ') cp = U'D';
    }
    return out;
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
    return nfc(toUtf8(out));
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

bool VietnamesePhonology::isConsonant(const std::string &s) const {
    auto x = lower(s);
    return in(x, onsets) || in(x, finals);
}

bool VietnamesePhonology::isVowel(const std::string &s) const {
    if (s.empty()) {
        return false;
    }

    auto x = fromUtf8(unicode::lower(nfc(s)));
    auto stripped = fromUtf8(stripTone(toUtf8(x)));

    bool has_vietnamese_vowel = false;
    for (char32_t c : stripped) {
        if (c == U'ă' || c == U'â' || c == U'ê' || c == U'ô' || c == U'ơ' || c == U'ư') {
            has_vietnamese_vowel = true;
            break;
        }
    }

    if (has_vietnamese_vowel) {
        return in(stripped, vowels);
    }

    for (const U32 &v : vowels) {
        if (bare32(v).rfind(bare32(x), 0) == 0 && bare32(v) == bare32(x)) {
            return true;
        }
    }

    return false;
}

bool VietnamesePhonology::isOnsetPrefix(const std::string &s) const {
    return prefixOf(lower(s), onsets);
}

bool VietnamesePhonology::isNucleusPrefix(const std::string &s) const {
    auto x = bare32(lower(s));
    if (x.empty()) return false;

    for (const U32 &v : vowels) {
        if (bare32(v).rfind(x, 0) == 0) {
            return true;
        }
    }
    return false;
}

bool VietnamesePhonology::isRhymePrefix(const std::string &s) const {
    auto x = bare32(lower(s));

    if (isNucleusPrefix(toUtf8(x))) {
        return true;
    }

    for (size_t i = 1; i < x.size(); ++i) {
        auto vp = x.substr(0, i);
        auto fp = x.substr(i);

        bool is_valid_vowel = isVowel(toUtf8(vp)) || isNucleusPrefix(toUtf8(vp));
        if (is_valid_vowel && prefixOf(fp, finals)) {
            return true;
        }
    }
    return false;
}

bool VietnamesePhonology::isValidShape(const std::string &s) const {
    auto noTone = fromUtf8(unicode::lower(stripTone(nfc(s))));
    auto b = bare32(noTone);

    if (b.empty()) return false;

    auto onset = onsetOf(b);
    auto rest = b.substr(onset.size());

    // Fix: Xử lý ngoại lệ cho "gi" (và "gì", "gỉ" ...)
    // Khi onset nhận diện toàn bộ chữ là "gi" và không còn phần vần, nó vấn là từ hợp lệ.
    if (rest.empty()) {
        return b == U"gi";
    }

    auto final = finalOf(rest);
    auto vb = rest.substr(0, rest.size() - final.size());

    if (vb.empty()) return false;

    auto vs = noTone.substr(onset.size(), vb.size());

    if (!in(vs, vowels)) return false;

    bool triple = tripleVowels.count(vs);

    // Fix: Xử lý ngoại lệ cho "uyê"
    // "uyê" bát buộc phải đi kèm âm cuối (n, t). Không bị giới hạn bởi luật cấm của nguyên âm ba.
    if (vs == U"uyê") {
        return !final.empty();
    }
    // Các nguyên âm ba khác không được có âm cuối.
    return !(triple && !final.empty());
}

bool VietnamesePhonology::canGrow(const std::string &s) const {
    auto b = bare32(lower(s));
    if (b.empty()) return true;

    auto onset = onsetOf(b);
    if (onset.empty()) {
        for (int n : {3, 2, 1}) {
            if (n <= static_cast<int>(b.size()) && isOnsetPrefix(toUtf8(b.substr(0, n)))) {
                onset = b.substr(0, n);
                break;
            }
        }
    }

    auto rest = b.substr(onset.size());
    return rest.empty() || isRhymePrefix(toUtf8(rest));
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
    int base = onset.size();

    if (onset.size() && onset.back() == U'q' && vb[0] == U'u') return base + 1;
    if (onset == U"gi" && vb[0] == U'i' && vb.size() > 1) return 1;
    if (vs.rfind(U"ươ", 0) == 0 || vs.rfind(U"uơ", 0) == 0) return base + 1;
    if (vs.rfind(U"ưa", 0) == 0) return base;

    for (size_t i = 0; i < vs.size(); ++i) {
        if (vs[i] == U'ă' || vs[i] == U'â' || vs[i] == U'ê' || vs[i] == U'ô' || vs[i] == U'ơ' || vs[i] == U'ư') {
            return base + i;
        }
    }

    int pos;
    if (final.empty()) {
        pos = std::max<int>(static_cast<int>(vb.size()) - 2, 0);
        if (vb == U"oa" || vb == U"oe" || vb == U"uy") {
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
    int idx = validToneIndex(toUtf8(no));

    if (idx < 0 || idx >= static_cast<int>(no.size()) || !plain.count(bare32({no[idx]}).front())) {
        return s;
    }

    U32 nfdChar = nfd(toUtf8({no[idx]}));
    nfdChar.push_back(tones[tone - 1]);
    no[idx] = fromUtf8(nfc(toUtf8(nfdChar)))[0];

    return toUtf8(no);
}

std::string VietnamesePhonology::placeTone(const std::string &s, int tone) const {
    return restoreCase(s, transformTone(unicode::lower(s), tone));
}

std::string VietnamesePhonology::transformMark(const std::string &s, int mark) const {
    if (mark < 1 || mark > 4) return s;
    if (mark == 4) return s.rfind("d", 0) == 0 ? "đ" + s.substr(1) : s;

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
    auto out = bare(s);
    for (int m : wordMark(s)) {
        if (m) {
            out = placeMark(out, m);
        }
    }
    return placeTone(out, wordTone(s));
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
            return i;
        }
    }
    return -1;
}

} // namespace vipy::vietnamese