#include "vietnamese/vietnamese_input_method.hpp"
#include "vietnamese/vietnamese_phonology.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

#include "vietnamese/unicode.hpp"

using vipy::InputMethod;
using vipy::vietnamese::VietnameseInputMethod;
using vipy::vietnamese::VietnamesePhonology;

static std::string type(VietnameseInputMethod &engine, const std::string &keys) {
    for (char key : keys) engine.processKey(std::string(1, key));
    return engine.preedit();
}

static bool referenceCanGrow(const VietnamesePhonology &phon,
                             const std::string &input) {
    static constexpr std::array<std::string_view, 27> onsets = {
        "b", "c", "d", "g", "h", "k", "l", "m", "n", "q", "r",
        "s", "t", "v", "x", "ch", "gh", "gi", "kh", "nh", "ng", "ph",
        "qu", "th", "tr", "ngh", "d"};
    const auto bare = vipy::unicode::fromUtf8(phon.bare(
        vipy::unicode::lower(input)));
    if (bare.empty()) {
        return true;
    }

    std::u32string onset;
    for (std::string_view candidate : onsets) {
        if (candidate.size() > onset.size() &&
            bare.compare(0, candidate.size(),
                         vipy::unicode::fromUtf8(std::string(candidate))) == 0) {
            onset = vipy::unicode::fromUtf8(std::string(candidate));
        }
    }

    if (onset.empty()) {
        for (size_t length : {3U, 2U, 1U}) {
            if (length <= bare.size() &&
                phon.isOnsetPrefix(vipy::unicode::toUtf8(
                    bare.substr(0, length)))) {
                return length == bare.size();
            }
        }
    }

    const auto rest = bare.substr(onset.size());
    return rest.empty() ||
           phon.isRhymePrefix(vipy::unicode::toUtf8(rest));
}

static void assertCanGrowDifferential(const VietnamesePhonology &phon) {
    constexpr std::string_view alphabet = "aeioubcdghn";
    std::string candidate;
    auto enumerate = [&](auto &&self, size_t remaining) -> void {
        if (!candidate.empty()) {
            const bool actual = phon.canGrow(candidate);
            const bool expected = referenceCanGrow(phon, candidate);
            if (actual != expected) {
                std::cerr << "canGrow differential mismatch: " << candidate
                          << " actual=" << actual << " expected=" << expected
                          << '\n';
                assert(actual == expected);
            }
        }
        if (remaining == 0) {
            return;
        }
        for (char letter : alphabet) {
            candidate.push_back(letter);
            self(self, remaining - 1);
            candidate.pop_back();
        }
    };
    enumerate(enumerate, 4);

    for (const std::string &input : {
             std::string("nghiêung"), std::string("NGHIÊNG"),
             vipy::unicode::toUtf8(vipy::unicode::nfd("nghiêng")),
             std::string("nghiêungxthij"), std::string("đường"),
             vipy::unicode::toUtf8(vipy::unicode::nfd("đường"))}) {
        assert(phon.canGrow(input) == referenceCanGrow(phon, input));
    }
}

int main() {
    assert(vipy::unicode::nfd(U"ế") == vipy::unicode::nfd("ế"));
    assert(vipy::unicode::nfd(U"đường") == vipy::unicode::nfd("đường"));

    VietnamesePhonology phon;
    assertCanGrowDifferential(phon);
    assert(!phon.canGrow("nghiêung"));
    assert(!phon.isValidShape("nghiêung"));
    assert(phon.stripTone("tiếng") == "tiêng");
    assert(phon.stripTone(vipy::unicode::toUtf8(
               vipy::unicode::nfd("tiếng"))) == "tiêng");
    assert(phon.stripTone("nguyễnđường") == "nguyênđương");
    assert(phon.stripTone(vipy::unicode::toUtf8(
               vipy::unicode::nfd("nguyễnđường"))) == "nguyênđương");
    assert(phon.placeTone("tiêng", 1) == "tiếng");
    assert(phon.placeMark("duong", 3) == "dương");
    assert(phon.placeMark("d", 4) == "đ");
    assert(phon.placeTone("TIÊNG", 1) == "TIẾNG");
    assert(phon.placeMark("DUONG", 3) == "DƯƠNG");
    assert(phon.canPlaceMark("a", 1));
    assert(phon.canPlaceMark("A", 1));
    assert(phon.canPlaceMark("e", 2));
    assert(phon.canPlaceMark("o", 3));
    assert(phon.canPlaceMark("d", 4));
    assert(!phon.canPlaceMark("s", 1));
    assert(!phon.canPlaceMark("a", 5));
    assert(phon.isValidShape("tiếng"));
    assert(phon.isValidShape("đường"));
    assert(phon.isValidShape("sách"));
    assert(phon.isValidShape("cánh"));
    assert(phon.isValidShape("sang"));
    assert(phon.isValidShape("cam"));
    assert(phon.isValidShape("cáp"));
    assert(phon.isValidShape("cát"));
    assert(phon.isValidShape("ác"));
    assert(!phon.isValidShape("sax"));
    assert(!phon.isValidShape("iêuc"));
    assert(phon.isValidShape(vipy::unicode::toUtf8(
        vipy::unicode::nfd("đường"))));
    assert(phon.isValidShape(vipy::unicode::toUtf8(
        vipy::unicode::nfd("nguyễn"))));
    assert(!phon.isValidShape(vipy::unicode::toUtf8(
        vipy::unicode::nfd("iêuc"))));

    assert(phon.canGrow("p"));
    assert(phon.canGrow("ph"));
    assert(!phon.canGrow("pa"));
    assert(!phon.canGrow("par"));
    assert(phon.canGrow("toan"));
    assert(phon.canGrow("tuan"));
    assert(phon.canGrow("suon"));
    assert(!phon.canGrow("uin"));
    assert(!phon.canGrow("ieuc"));
    assert(phon.getFinalConsonant("mic") == "c");
    assert(phon.getFinalConsonant("tiêng") == "ng");
    assert(phon.getFinalConsonant("le") == "");

    VietnameseInputMethod telex;
    assert(type(telex, "tieengs") == "tiếng");
    telex.reset();
    assert(type(telex, "tieengS") == "tiếng");
    telex.reset();
    assert(type(telex, "dduowngf") == "đường");
    telex.reset();
    assert(type(telex, "aw") == "ă");
    telex.reset();
    assert(type(telex, "uw") == "ư");
    telex.reset();
    assert(type(telex, "ww") == "w");

    vipy::vietnamese::TelexSchema telexSchema;
    assert(telexSchema.isTone("S") == telexSchema.isTone("s"));
    assert(telexSchema.match("a", "S").type ==
           vipy::vietnamese::ActionType::Tone);
    assert(telexSchema.match("a", "S").type ==
           telexSchema.match("a", "s").type);
    assert(telexSchema.match("t", "W").type ==
           vipy::vietnamese::ActionType::LoneW);
    assert(telexSchema.isTone("ẞ") == -1);
    assert(telexSchema.match("cat", "s").type ==
           vipy::vietnamese::ActionType::Tone);
    assert(telexSchema.match("cat", "f").type ==
           vipy::vietnamese::ActionType::None);
    assert(telexSchema.match("mic", "r").type ==
           vipy::vietnamese::ActionType::None);
    assert(telexSchema.match("mic", "s").type ==
           vipy::vietnamese::ActionType::Tone);

    VietnameseInputMethod vni(InputMethod::Vni);
    assert(type(vni, "a8") == "ă");
    vni.reset();
    assert(type(vni, "du7ng2") == "dừng");
    vni.reset();
    assert(type(vni, "d9") == "đ");

    VietnameseInputMethod resultEngine;
    auto consumedResult = resultEngine.processKey("t");
    assert(consumedResult.consumed);
    assert(consumedResult.commit.empty());
    auto commitResult = resultEngine.processKey("Space");
    assert(!commitResult.consumed);
    assert(commitResult.commit == "t");
    assert(resultEngine.preedit().empty());

    VietnameseInputMethod macros;
    macros.setMacroFile("vietnamese.macro");
    type(macros, "ko");
    assert(macros.commitText() == "không");

    // --- spellCheck: "tiễng" có cấu trúc hợp lệ nhưng KHÔNG phải từ thật -> xả về raw ---
    VietnameseInputMethod spellcheckEngine;
    spellcheckEngine.setConfig("enable_auto_decompose", false); // cô lập, chỉ xét spellCheck
    spellcheckEngine.setConfig("enable_spell_check", true);
    assert(type(spellcheckEngine, "tieengx") == "tiễng"); // reconstruction ráp đúng "tiễng"
    assert(spellcheckEngine.commitText() == "tieengx");   // dict_ báo invalid -> commit xả về raw_

    spellcheckEngine.reset();
    spellcheckEngine.setConfig("enable_spell_check", false);
    type(spellcheckEngine, "tieengx");
    assert(spellcheckEngine.commitText() == spellcheckEngine.preedit()); // tắt spellCheck -> giữ "tiễng"

    // --- autoDecompose: nguyên âm ba + phụ âm cuối = sai cấu trúc -> xả về raw ---
    VietnameseInputMethod decomposeEngine;
    decomposeEngine.setConfig("enable_spell_check", false); // cô lập, chỉ xét autoDecompose
    decomposeEngine.setConfig("enable_auto_decompose", true);
    assert(type(decomposeEngine, "ieeuc") == "ieeuc");  // iêu không nhận phụ âm cuối -> rollback về raw_
    assert(decomposeEngine.commitText() == "ieeuc");    // base_ rỗng -> commit giữ raw_
    decomposeEngine.reset();
    assert(type(decomposeEngine, "nguyeenx") == "nguyễn");
    assert(decomposeEngine.commitText() == "nguyễn"); // isValidShape("nguyễn")==true -> không xả raw_
    decomposeEngine.reset();
    assert(type(decomposeEngine, "gif") == "gì"); // reconstruction ráp đúng "gì"
    assert(decomposeEngine.commitText() == "gì"); // isValidShape("gì")==true -> không xả raw_


    decomposeEngine.reset();
    decomposeEngine.setConfig("enable_auto_decompose", false);
    type(decomposeEngine, "ieeuc");
    assert(decomposeEngine.commitText() == decomposeEngine.preedit()); // tắt -> giữ "ieeuc"

    // --- BackSpace: xóa 1 ký tự hiển thị cuối, KHÔNG "undo" từng thao tác gõ dấu ---
    VietnameseInputMethod bsEngine;
    assert(type(bsEngine, "tieensfjs") == "tiến");
    bsEngine.processKey("BackSpace");
    assert(bsEngine.preedit() == "tiế");
    bsEngine.processKey("BackSpace");
    assert(bsEngine.preedit() == "ti");
    bsEngine.processKey("BackSpace");
    assert(bsEngine.preedit() == "t");
    bsEngine.processKey("BackSpace");
    assert(bsEngine.preedit() == "");

    // --- BackSpace đồng bộ raw_: commit vẫn xả raw keystroke đã gõ ---
    VietnameseInputMethod desyncEngine;
    assert(type(desyncEngine, "tieensfjs") == "tiến");
    desyncEngine.processKey("BackSpace");
    assert(desyncEngine.preedit() == "tiế");
    std::string committed = desyncEngine.commitText();
    assert(committed == "tieesfjs");

    // --- P013: mọi phím đặc biệt phải dispatch y hệt sau khi chặn theo độ dài ---
    // Nhóm phím điều hướng + Tab: commit nội dung đang compose rồi trả tiếp.
    for (const std::string &key : {"Left", "Up", "Right", "Down", "Home",
                                   "End", "PageUp", "PageDown", "Delete",
                                   "Tab"}) {
        VietnameseInputMethod engine;
        assert(type(engine, "tieeng") == "tiêng");
        const auto r = engine.processKey(key);
        assert(!r.consumed);
        assert(r.commit == "tiêng");
        assert(engine.preedit().empty());
    }

    // Escape: hủy preedit, tiêu thụ phím, không commit.
    {
        VietnameseInputMethod engine;
        assert(type(engine, "tieeng") == "tiêng");
        const auto r = engine.processKey("Escape");
        assert(r.consumed);
        assert(r.commit.empty());
        assert(engine.preedit().empty());
    }

    // Escape khi preedit rỗng: không tiêu thụ, không commit.
    {
        VietnameseInputMethod engine;
        const auto r = engine.processKey("Escape");
        assert(!r.consumed);
        assert(r.commit.empty());
    }

    // Return / Space: commit rồi trả tiếp.
    for (const std::string &key : {"Return", "Space"}) {
        VietnameseInputMethod engine;
        assert(type(engine, "tieeng") == "tiêng");
        const auto r = engine.processKey(key);
        assert(!r.consumed);
        assert(r.commit == "tiêng");
        assert(engine.preedit().empty());
    }

    // Phím chữ 1 ký tự vẫn phải đi qua logic Telex, không bị guard bỏ sót.
    {
        VietnameseInputMethod loneW;
        assert(type(loneW, "w") == "ư");   // "w" đứng một mình -> ư
        VietnameseInputMethod plain;
        assert(type(plain, "a") == "a");
        VietnameseInputMethod tone;
        assert(type(tone, "tieeng") == "tiêng");
    }

    // Phím 1 ký tự khi preedit rỗng phải được tiêu thụ như bình thường.
    {
        VietnameseInputMethod engine;
        const auto r = engine.processKey("s");
        assert(r.consumed);
        assert(r.commit.empty());
        assert(engine.preedit() == "s");
    }

    // --- toUtf8: encoder nhanh phải cho byte-identical với ICU ---
    {
        using vipy::unicode::detail::toUtf8ViaIcu;
        using vipy::unicode::toUtf8;

        assert(toUtf8({}) == "");
        assert(toUtf8(U"t") == "t");
        assert(toUtf8(U"nghiêng") == "nghiêng");
        const std::u32string nfdForm = vipy::unicode::nfd("nghiêng");
        assert(toUtf8(nfdForm) == toUtf8ViaIcu(nfdForm));
        assert(toUtf8(nfdForm) != "nghiêng"); // vẫn giữ dạng phân rã

        // Ranh giới 1/2/3/4 byte
        const std::u32string edges = {0x7F,   0x80,    0x7FF,   0x800,
                                      0xFFFF, 0x10000, 0x10FFFF};
        assert(toUtf8(edges) == toUtf8ViaIcu(edges));

        // Surrogate lẻ và giá trị ngoài Unicode: phải rơi về đường lùi ICU
        const std::u32string oddities = {U'a', 0xD800, U'b', 0xDFFF, 0x110000};
        assert(toUtf8(oddities) == toUtf8ViaIcu(oddities));

        // Differential ngẫu nhiên có định: so encoder mới với bản ICU gốc
        uint64_t state = 0x9E3779B97F4A7C15ull;
        auto next = [&state]() {
            state = state * 6364136223846793005ull + 1442695040888963407ull;
            return static_cast<uint32_t>(state >> 32);
        };
        for (int iter = 0; iter < 200000; ++iter) {
            std::u32string value;
            const int length = static_cast<int>(next() % 8);
            for (int i = 0; i < length; ++i) {
                const uint32_t pick = next();
                char32_t cp;
                switch (pick % 5) {
                case 0:
                    cp = static_cast<char32_t>(U'a' + pick % 26);
                    break;
                case 1:
                    cp = static_cast<char32_t>(0x00E0 + pick % 0x20);
                    break;
                case 2:
                    cp = static_cast<char32_t>(0x0300 + pick % 0x30);
                    break;
                case 3:
                    cp = static_cast<char32_t>(0xD800 + pick % 0x800);
                    break;
                default:
                    cp = static_cast<char32_t>(pick);
                    break;
                }
                value.push_back(cp);
            }
            assert(toUtf8(value) == toUtf8ViaIcu(value));
        }
    }

    // --- normalize / lower / upper: fast path ASCII phải khớp ICU ---
    {
        const auto icuNormalize = [](const std::string &value, bool nfd) {
            UErrorCode status = U_ZERO_ERROR;
            const auto *normalizer = nfd ? icu::Normalizer2::getNFDInstance(status)
                                         : icu::Normalizer2::getNFCInstance(status);
            icu::UnicodeString input = icu::UnicodeString::fromUTF8(value), output;
            normalizer->normalize(input, output, status);
            return vipy::unicode::fromUnicode(output);
        };
        const auto icuCase = [](const std::string &value, bool toUpper) {
            icu::UnicodeString text = icu::UnicodeString::fromUTF8(value);
            if (toUpper) {
                text.toUpper();
            } else {
                text.toLower();
            }
            std::string out;
            text.toUTF8String(out);
            return out;
        };
        const auto check = [&](const std::string &value) {
            assert(vipy::unicode::lower(value) == icuCase(value, false));
            assert(vipy::unicode::upper(value) == icuCase(value, true));
            assert(vipy::unicode::normalize(value, false) ==
                   icuNormalize(value, false));
            assert(vipy::unicode::normalize(value, true) ==
                   icuNormalize(value, true));
            assert(vipy::unicode::nfc(value) ==
                   vipy::unicode::toUtf8(icuNormalize(value, false)));
            assert(vipy::unicode::nfd(value) == icuNormalize(value, true));
            const auto u32 = vipy::unicode::fromUtf8(value);
            assert(vipy::unicode::normalize(u32, false) ==
                   icuNormalize(value, false));
            assert(vipy::unicode::normalize(u32, true) ==
                   icuNormalize(value, true));
        };

        check("");
        check("ABC");
        check("aZ09 ,.-");
        check("Tieng");
        check("nghiêng");
        check("NGHIÊNG");
        check("tiếng");
        check("ĂăÂâÊêÔôƠơĐđƯư");
        check(std::string("a\0B", 3)); // NUL nhúng: không được dùng strlen
        check(vipy::unicode::toUtf8(vipy::unicode::nfd("nghiêng")));

        uint64_t state = 0xDEADBEEFCAFEBABEull;
        auto next = [&state]() {
            state = state * 6364136223846793005ull + 1442695040888963407ull;
            return static_cast<uint32_t>(state >> 32);
        };
        for (int iter = 0; iter < 100000; ++iter) {
            std::string value;
            const int length = static_cast<int>(next() % 10);
            for (int i = 0; i < length; ++i) {
                const uint32_t pick = next();
                char32_t cp;
                switch (pick % 6) {
                case 0:
                    cp = U'A' + pick % 26;
                    break;
                case 1:
                    cp = U'a' + pick % 26;
                    break;
                case 2:
                    cp = U' ' + pick % 0x5F;
                    break;
                case 3:
                    cp = U'à' + pick % 0x20;
                    break;
                case 4:
                    cp = U'ă' + pick % 0x10;
                    break;
                default:
                    cp = 0x0300 + pick % 0x20;
                    break;
                }
                value += vipy::unicode::toUtf8(std::u32string{cp});
            }
            check(value);
        }
    }

    // --- spellCheck + autoDecompose: từ tiếng Anh không trong dict -> xả raw ---
    {
        VietnameseInputMethod engine;
        engine.setConfig("enable_spell_check", true);
        engine.setConfig("enable_auto_decompose", true);

        assert(type(engine, "ler") == "lẻ");
        assert(engine.commitText() == "lẻ");
        engine.reset();

        assert(type(engine, "lera") == "lera");
        assert(engine.commitText() == "lera");
        engine.reset();

        assert(type(engine, "leral") == "leral");
        assert(engine.commitText() == "leral");
        engine.reset();

        assert(type(engine, "par") == "par");
        assert(engine.commitText() == "par");
        engine.reset();

        assert(type(engine, "part") == "part");
        assert(engine.commitText() == "part");
        engine.reset();

        assert(type(engine, "parta") == "parta");
        assert(engine.commitText() == "parta");
        engine.reset();

        assert(type(engine, "partal") == "partal");
        assert(engine.commitText() == "partal");
        engine.reset();

        assert(type(engine, "wi") == "ưi");
        assert(engine.commitText() == "ưi");
        engine.reset();

        assert(type(engine, "win") == "win");
        assert(engine.commitText() == "win");
        engine.reset();

        assert(type(engine, "wind") == "wind");
        assert(engine.commitText() == "wind");
        engine.reset();

        assert(type(engine, "windo") == "windo");
        assert(engine.commitText() == "windo");
        engine.reset();

        assert(type(engine, "window") == "window");
        assert(engine.commitText() == "window");
        engine.reset();

        assert(type(engine, "micr") == "micr");
        assert(engine.commitText() == "micr");
        engine.reset();

        assert(type(engine, "micro") == "micro");
        assert(engine.commitText() == "micro");
        engine.reset();

        assert(type(engine, "micros") == "micros");
        assert(engine.commitText() == "micros");
        engine.reset();

        assert(type(engine, "microso") == "microso");
        assert(engine.commitText() == "microso");
        engine.reset();

        assert(type(engine, "microsof") == "microsof");
        assert(engine.commitText() == "microsof");
        engine.reset();

        assert(type(engine, "microsoft") == "microsoft");
        assert(engine.commitText() == "microsoft");
        engine.reset();
    }

    // --- spellCheck + autoDecompose + BackSpace ---
    {
        VietnameseInputMethod engine;
        engine.setConfig("enable_spell_check", true);
        engine.setConfig("enable_auto_decompose", true);

        assert(type(engine, "hieenj") == "hiện");
        engine.processKey("BackSpace");
        assert(engine.commitText() == "hieej");
        engine.reset();

        assert(type(engine, "thuowngr") == "thưởng");
        engine.processKey("BackSpace");
        assert(engine.commitText() == "thuownr");
        engine.reset();

        assert(type(engine, "thuowngr") == "thưởng");
        engine.processKey("BackSpace");
        engine.processKey("BackSpace");
        assert(engine.commitText() == "thuở");
        engine.reset();

        assert(type(engine, "thuowngr") == "thưởng");
        engine.processKey("BackSpace");
        engine.processKey("BackSpace");
        engine.processKey("BackSpace");
        assert(engine.commitText() == "thu");
    }

    // --- BackSpace ở chế độ literal: xử lý lại raw_ còn lại
    // để trở lại làm việc với Tiếng Việt khi chuỗi còn lại
    // khả thi về âm vị học, thay vì ở lại literal mãi ---
    {
        VietnameseInputMethod engine;
        engine.setConfig("enable_spell_check", true);
        engine.setConfig("enable_auto_decompose", true);

        assert(type(engine, "par") == "par");
        engine.processKey("BackSpace");
        assert(engine.preedit() == "pa");
        engine.processKey("BackSpace");
        assert(engine.preedit() == "p");
        engine.processKey("h");
        assert(engine.preedit() == "ph");
        engine.processKey("a");
        assert(engine.preedit() == "pha");
        engine.processKey("n");
        assert(engine.preedit() == "phan");
        engine.processKey("x");
        assert(engine.preedit() == "phấn");
        engine.reset();

        assert(type(engine, "micr") == "micr");
        engine.processKey("BackSpace");
        assert(engine.preedit() == "mic");
        engine.processKey("s");
        assert(engine.preedit() == "míc");
        engine.reset();

        assert(type(engine, "win") == "win");
        engine.processKey("BackSpace");
        assert(engine.preedit() == "ưi");
        engine.processKey("n");
        assert(engine.preedit() == "win");
        engine.reset();

        assert(type(engine, "lera") == "lera");
        engine.processKey("BackSpace");
        assert(engine.preedit() == "lẻ");
        engine.processKey("n");
        assert(engine.preedit() == "lẻn");
        engine.reset();

        assert(type(engine, "lerr") == "ler");
        engine.processKey("BackSpace");
        assert(engine.preedit() == "lẻ");
        engine.reset();

        assert(type(engine, "ww") == "w");
        engine.processKey("BackSpace");
        assert(engine.preedit() == "ư");
        engine.processKey("w");
        assert(engine.preedit() == "w");
        engine.reset();
    }

    std::cout << "Vietnamese regression tests passed\n";
}
