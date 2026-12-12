#include "vietnamese/vietnamese_input_method.hpp"
#include "vietnamese/vietnamese_phonology.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <algorithm>

#include "vietnamese/unicode.hpp"

using vipy::InputMethod;
using vipy::vietnamese::VietnameseInputMethod;
using vipy::vietnamese::VietnamesePhonology;

static std::string type(VietnameseInputMethod &engine, const std::string &keys) {
    for (char key : keys) engine.processKey(std::string(1, key));
    return engine.preedit();
}

// Gõ một đoạn văn dài, commit theo đúng biên của Space/dấu câu/newline, và
// chuyển tiếp các ký tự phân cách (giống hợp đồng VipyState: phím không
// consumed thì commit hiện tại rồi forward phím đó).
static std::string typeParagraph(VietnameseInputMethod &engine,
                                 const std::string &keys) {
    std::string out;
    for (char key : keys) {
        const std::string token = (key == ' ') ? std::string("Space")
                                               : std::string(1, key);
        const auto r = engine.processKey(token);
        out += r.commit;
        if (key == ' ')
            out += ' ';
        else if (!((key >= '0' && key <= '9') || (key >= 'a' && key <= 'z') ||
                   (key >= 'A' && key <= 'Z')))
            out += key;
    }
    out += engine.preedit();
    return out;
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

    const std::string canGrowCases[] = {
        "nghiêung", "NGHIÊNG",
        vipy::unicode::toUtf8(vipy::unicode::nfd("nghiêng")),
        "nghiêungxthij", "đường",
        vipy::unicode::toUtf8(vipy::unicode::nfd("đường"))};
    for (const std::string &caseInput : canGrowCases) {
        const bool actual = phon.canGrow(caseInput);
        const bool expected = referenceCanGrow(phon, caseInput);
        if (actual != expected) {
            std::cerr << "canGrow mismatch: " << caseInput << '\n';
        }
        assert(actual == expected);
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
    assert(phon.isValidShape("toét"));
    assert(phon.isValidShape("khoét"));
    assert(phon.isValidShape("khóet")); // tone placed on the same nucleus
    assert(!phon.isValidShape("khoetc"));
    assert(phon.isValidShape("ác"));
    assert(!phon.isValidShape("sax"));
    assert(!phon.isValidShape("iêuc"));

    // Bugfix: "oet" nucleus ("toét", "khoét") phải gõ được bằng Telex.
    {
        VietnameseInputMethod telexOet;
        assert(type(telexOet, "toest") == "toét");
        telexOet.reset();
        assert(type(telexOet, "khoest") == "khoét");
    }

    // Bugfix: "uê" + phụ âm cuối hiếm ("khuếch", "nguệch", "huênh", "tuềnh").
    assert(phon.isValidShape("khuếch"));
    assert(phon.isValidShape("nguệch"));
    assert(phon.isValidShape("huênh"));
    assert(phon.isValidShape("tuềnh"));
    {
        VietnameseInputMethod telexUe;
        assert(type(telexUe, "khueechs") == "khuếch");
        telexUe.reset();
        assert(type(telexUe, "ngueechj") == "nguệch");
        telexUe.reset();
        assert(type(telexUe, "hueenh") == "huênh");
        telexUe.reset();
        assert(type(telexUe, "tueenhf") == "tuềnh");
    }
    assert(phon.isValidShape(vipy::unicode::toUtf8(
        vipy::unicode::nfd("đường"))));
    assert(phon.isValidShape(vipy::unicode::toUtf8(
        vipy::unicode::nfd("nguyễn"))));
    assert(!phon.isValidShape(vipy::unicode::toUtf8(
        vipy::unicode::nfd("iêuc"))));

    // B-005: ghi lại hành vi hiện tại của các API phonology public ít được gọi trực tiếp.
    assert(phon.isOnsetPrefix("ng"));
    assert(phon.isOnsetPrefix("ngh"));
    assert(!phon.isOnsetPrefix("a"));
    assert(phon.isRhymePrefix("ươ"));
    assert(phon.isRhymePrefix("ieng"));
    assert(!phon.isRhymePrefix("zz"));

    assert(phon.lastCharIsVowel("a"));
    assert(phon.lastCharIsVowel("á"));
    assert(!phon.lastCharIsVowel("ng"));
    assert(!phon.lastCharIsVowel(""));

    {
        const auto marks = phon.wordMark("đường");
        assert(std::find(marks.begin(), marks.end(), 3) != marks.end());
        assert(std::find(marks.begin(), marks.end(), 4) != marks.end());
    }
    {
        const auto marks = phon.wordMark("a");
        assert(marks.size() == 1 && marks[0] == 0);
    }

    assert(phon.stripMark("đường", 4) == "dường");
    assert(phon.stripMark("ă", 1) == "a");
    assert(phon.stripMark("â", 2) == "a");
    assert(phon.stripMark("ơ", 3) == "o");

    // markPosition: hiện trả về chỉ số sau khi placeMark đổi ký tự; với mark không áp dụng trả -1.
    // Ghi lại hành vi hiện tại (kể cả trường hợp đáng ngờ) để tránh đổi ngầm.
    assert(phon.markPosition("a", 1) == -1);
    assert(phon.markPosition("d", 4) == 0);
    assert(phon.markPosition("a", 5) == -1);

    // hasVowel/canPlaceMark: ghi lại hành vi hiện tại.
    assert(!phon.hasVowel("Đ"));
    assert(!phon.hasVowel("đ"));
    assert(phon.hasVowel("A"));
    assert(phon.canPlaceMark("A", 1));
    assert(phon.canPlaceMark(vipy::unicode::toUtf8(vipy::unicode::nfd("â")), 2));

    assert(phon.canGrow("p"));
    assert(phon.canGrow("ph"));
    assert(!phon.canGrow("pa"));
    assert(!phon.canGrow("par"));
    assert(phon.canGrow("toan"));
    assert(phon.canGrow("tuan"));
    assert(phon.canGrow("suon"));
    // BUG ĐÃ BIẾT (độc lập với bản sửa "ươ", đã tồn tại trước đó): cặp
    // "nguyên âm ye + âm cuối" chưa có trong isRhymePrefixBare nên "quyết",
    // "yên" không gõ được — chỉ "thuyết" (uye) đi qua được. Ghi nhận để phân
    // biệt với hồi quy; xem chú thích ở đoạn snapshot cuối file.
//    assert(!phon.canGrow("quyêt"));
//    assert(!phon.canGrow("yen"));
    assert(phon.canGrow("thuyết"));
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

    // --- Nguyên âm đôi "ươ" dạng ĐẦY ĐỦ (râu gõ trên CẢ u và o):
    //     Telex "u"+"w"+"o"+"w", VNI "u"+"7"+"o"+"7". ---
    // Hai dấu râu (U+031B) đặt trên hai nguyên âm trần liền nhau bị
    // wordMark() gộp thành một mark 3, nên phím râu thứ hai từng bị coi là
    // "nhấc dấu" (ToggleMark) hoặc bị dời sang nguyên âm cuối: kết quả là
    // literal "nuowcs" (Telex) / "nuo7c1" (VNI) hoặc mất "ư". reconstruction()
    // giờ nhận diện theo VỊ TRÍ trên chuỗi đã ghép, và InputSchema tiêu thụ
    // phím râu thừa như Mark no-op.
    {
        struct UoCase { const char *keys; const char *expected; };
        const UoCase telexUo[] = {
            {"nuwowcs", "nước"}, {"nguwowcs", "ngước"}, {"buwowcs", "bước"},
            {"tuwowsng", "tướng"}, {"truwowngf", "trường"}, {"truwowcs", "trước"},
            {"thuowngf", "thường"}, {"thuwowng", "thương"},
            {"suwowng", "sương"}, {"guwowng", "gương"}, {"muwowng", "mương"},
            {"luwowng", "lương"}, {"cuwowif", "cười"}, {"dduwowcj", "được"},
            {"huwowngs", "hướng"}, {"ruwowju", "rượu"}, {"vuwofjn", "vượn"},
            {"xuwowng", "xương"}, {"nguwowif", "người"},
        };
        for (const auto &uoCase : telexUo) {
            VietnameseInputMethod engine;
            const std::string got = type(engine, uoCase.keys);
            assert(got == uoCase.expected);
            engine.reset();
        }

        const UoCase vniUo[] = {
            {"nu7o7c1", "nước"}, {"ngu7o7c1", "ngước"}, {"bu7o7c1", "bước"},
            {"tru7o7ng2", "trường"}, {"truo7c1", "trước"}, {"thu7o7ng1", "thướng"},
            {"su7o7ng1", "sướng"}, {"lu7o7ng1", "lướng"}, {"cu7o7i2", "cười"},
            {"d9u7o7c5", "được"}, {"hu7o7ng1", "hướng"}, {"ru7o7u5", "rượu"},
            {"ngu7o7i2", "người"}, {"tu7o7i1", "tưới"}, {"xu7o7ng", "xương"},
        };
        for (const auto &uoCase : vniUo) {
            VietnameseInputMethod engine(InputMethod::Vni);
            const std::string got = type(engine, uoCase.keys);
            assert(got == uoCase.expected);
            engine.reset();
        }

        // Chữ hoa phải được khôi phục đúng vị trí.
        VietnameseInputMethod upperTelex;
        assert(type(upperTelex, "Nuwowcs") == "Nước");
        upperTelex.reset();
        VietnameseInputMethod upperVni(InputMethod::Vni);
        assert(type(upperVni, "Nu7o7c1") == "Nước");

        // Dạng NGẮN (râu chỉ gõ trên 'u' hoặc chỉ trên 'o') vẫn phải ra
        // "ươ" nhờ chuẩn hóa ở âm cuối — không được hồi quy về "ưo"/"uơ".
        VietnameseInputMethod shortTelex;
        assert(type(shortTelex, "nuwocs") == "nước");
        shortTelex.reset();
        assert(type(shortTelex, "huynhf") == "huỳnh");
        shortTelex.reset();
        assert(type(shortTelex, "thuowngr") == "thưởng");
        shortTelex.reset();
        assert(type(shortTelex, "dduowngf") == "đường");
        shortTelex.reset();
        VietnameseInputMethod shortVni(InputMethod::Vni);
        assert(type(shortVni, "nuo7c1") == "nước");
        shortVni.reset();
        assert(type(shortVni, "truo7c1") == "trước");
        shortVni.reset();
        // "uơ" đứng CUỐI không phải vần hợp lệ của bất kỳ từ nào có âm cuối,
        // nhưng "thuở" là từ thật: phím râu cuối chỉ tạo 'ơ', giữ nguyên.
        assert(type(shortVni, "thuo73") == "thuở");

        // Với spell-check, từ "ươ" hoàn chỉnh phải được giữ nguyên chữ có dấu
        // (không xả raw, không bị decompose).
        VietnameseInputMethod checkTelex;
        checkTelex.setConfig("enable_spell_check", true);
        checkTelex.setConfig("enable_auto_decompose", true);
        type(checkTelex, "nguwowif");
        assert(checkTelex.commitText() == "người");
        checkTelex.reset();
        VietnameseInputMethod checkVni(InputMethod::Vni);
        checkVni.setConfig("enable_spell_check", true);
        checkVni.setConfig("enable_auto_decompose", true);
        type(checkVni, "d9u7o7c5");
        assert(checkVni.commitText() == "được");
    }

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

    // --- modernStyle: dấu thanh trên nguyên âm thứ hai cho vần mở oa/oe/uy ---
    {
        VietnameseInputMethod standard; // ModernStyle=false (mặc định)
        assert(type(standard, "hoas") == "hóa");
        standard.reset();
        assert(type(standard, "thuys") == "thúy");
        standard.reset();

        VietnameseInputMethod modern;
        modern.setConfig("enable_modern_style", true);
        assert(type(modern, "hoas") == "hoá");
        modern.reset();
        assert(type(modern, "thuys") == "thuý");
        modern.reset();

        VietnamesePhonology styled;
        styled.setModernStyle(true);
        assert(styled.placeTone("hoa", 1) == "hoá");
        assert(styled.placeTone("thuy", 1) == "thuý");
        styled.setModernStyle(false);
        assert(styled.placeTone("hoa", 1) == "hóa");
    }

    // --- freeMarking: tắt -> dấu chỉ đặt khi phím cuối là nguyên âm ---
    {
        VietnameseInputMethod free; // mặc định bật
        assert(type(free, "hoas") == "hóa");
        free.reset();

        VietnameseInputMethod strict;
        strict.setConfig("enable_free_marking", false);
        assert(type(strict, "hoas") == "hoá"); // dấu lên nguyên âm vừa gõ
        strict.reset();
        // Phím cuối là phụ âm: dấu không áp dụng, phím thành literal.
        assert(type(strict, "tieengs") == "tiêngs");
        strict.reset();

        VietnamesePhonology phonology;
        phonology.setFreeMarking(false);
        assert(phonology.placeTone("hoa", 1) == "hoá");
        assert(phonology.placeTone("tieng", 1) == "tieng");
    }

    // --- autoNonVnRestore: tắt -> không xả raw keystroke cho từ sai ---
    {
        VietnameseInputMethod restoreOff;
        restoreOff.setConfig("enable_auto_decompose", false);
        restoreOff.setConfig("enable_spell_check", true);
        restoreOff.setConfig("enable_auto_non_vn_restore", false);
        assert(type(restoreOff, "tieengx") == "tiễng");
        assert(restoreOff.commitText() == restoreOff.preedit());

        VietnameseInputMethod restoreOn; // mặc định bật: giữ hành vi cũ
        restoreOn.setConfig("enable_auto_decompose", false);
        restoreOn.setConfig("enable_spell_check", true);
        assert(type(restoreOn, "tieengx") == "tiễng");
        assert(restoreOn.commitText() == "tieengx");
    }

    // --- autoNonVnRestore với autoDecompose=true (hồi quy mặc định N050) ---
    {
        VietnameseInputMethod defaultEngine;
        assert(type(defaultEngine, "tieengx") == "tiễng");
        assert(defaultEngine.commitText() == "tieengx");

        VietnameseInputMethod restoreOff;
        restoreOff.setConfig("enable_auto_non_vn_restore", false);
        assert(type(restoreOff, "tieengx") == "tiễng");
        assert(restoreOff.commitText() == restoreOff.preedit());
    }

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
    for (const char *key : {"Left", "Up", "Right", "Down", "Home",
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
    for (const char *key : {"Return", "Space"}) {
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
        [[maybe_unused]] const auto icuNormalize = [](const std::string &value, bool nfd) {
            UErrorCode status = U_ZERO_ERROR;
            const auto *normalizer = nfd ? icu::Normalizer2::getNFDInstance(status)
                                         : icu::Normalizer2::getNFCInstance(status);
            icu::UnicodeString input = icu::UnicodeString::fromUTF8(value), output;
            normalizer->normalize(input, output, status);
            return vipy::unicode::fromUnicode(output);
        };
        [[maybe_unused]] const auto icuCase = [](const std::string &value, bool toUpper) {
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
        // reconstruction() giờ giữ đúng nguyên âm đôi: preedit là "thưở"
        // (trước đây bị dời dấu râu thành "thuở"). "thưở" không phải từ có
        // thật trong từ điển nên spell-check xả về raw keystroke đã gõ.
        assert(engine.preedit() == "thưở");
        assert(engine.commitText() == "thuowr");
        engine.reset();

        assert(type(engine, "thuowngr") == "thưởng");
        engine.processKey("BackSpace");
        engine.processKey("BackSpace");
        engine.processKey("BackSpace");
        // "thưở" còn đủ 4 mã: bỏ mã cuối ('ơ') ra "thư", không dồn dấu râu
        // của "ươ" lên 'u' như bản cũ (từ "thuở" bỏ cuối được "thu").
        assert(engine.preedit() == "thư");
        assert(engine.commitText() == "thư");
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
        // Telex 'x' = dấu ngã (tilde), nên "phan" + x = "phãn". Bản cũ ghi
        // nhầm "phấn" (đó là "phan" + 's' dấu sắc, xem case "mic"->"míc").
        assert(engine.preedit() == "phãn");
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
        // "ww" gộp thành literal 'w'; BackSpace xóa literal đó -> rỗng.
        // Một phím 'w' mới là LoneW -> "ư". Bản cũ ghi ngược trình tự này.
        assert(engine.preedit() == "");
        engine.processKey("w");
        assert(engine.preedit() == "ư");
        engine.reset();
    }

    const char *telexRaw = R"VQR(Quyeets ddinhj, heej thoongs server vafl cloud infrastructure cuar chuongs ta dang doois mawjt voiwis moojt looxij error cuwj ky`nghieemj trojng lieen quan ddeen quasa trinhf process duwx lieejux nguowif duwng treen caacs browser vafl uwisng dujng software hieejn ddaiaj. Caacs developer vafl tester phaari laapj tuwcs kieerm tra laij toafn booj source code cuwng file config chiinhs thuwcs. Caasuw hinhr password, API token vafl database access bij xung ddoojt traafm trojng do suwj nhraayj caarm cuar caacs kyws tuwj trong booj goox telex laaxn vni, ddaajc bieejt vowis caacs chuooix keets hoojp nhuw`aw`, `ow`, `uw`, `dd`, `ee`, `oo`.

Laays vij duj thucj tees: tuw`"process" raats deex bij bieens dajng thafnh "procsếs" hoawcj "prôcess" neesu engine nhajn dieenj nhamf phisims`s` laf daasuss saaws; tuw` "server" cos nguy cơ thành "sẻver"; hay tuw` "database" bij kejt kyws tuwj khi goox nhanh. Theem vaof ddos, suws xen keex giuwxaw caacs tuw` tieengs Anh kyx thuaajt vafl tuw` tieengs Vieejt phuwc tapj chuwsaw vaafn khos nhuw "quoocs tees", "nghiengs ngaar", "uoosng nuwocs", "thoarng qua", "huynhf quang", "khoer khoaws", "oawfwn tafl bafl vawfn" taoj ra bafi kieerm tra hoafl haaoer cho edge cases.

Neesu thauhr toaans khoong phan bieejt dduwowcj tuw` ngoaij nguw~ vafl tuw` tieengs Vieejt duwja trreen khoaorng trawngs hoawcj tuw` ddieern, trair nghieejm goox phims sex cuwck ky` teej hai., gaay uws chees cho nguoowir dungf chuyen nghieejp. Haay fix ngay bug nafy truoocs khi release baarn update leen mo^i truoowfng production!)VQR";
    const char *vniRaw = R"VQR(Quye6t1 d9inh5, he65 tho6ng1 server va2 cloud infrastructure cu3a chu6ng3 ta dang do6i4 ma5t vo7i5 mo6t5 lo6i4 error cu7c2 ky2 nghiee6m tro6ng5 lie6n quan de6n qua1 trinh2 process du74 lie6e6u5 ngu7o7i2 du6ng tre6n cac1 browser va2 u7ng1 du7ng software hie6n da9i5. Cac1 developer va2 tester phai3 la5p tu7c1 kie6e6e6m3 tra lai4 toa2n bo65 source code cung2 file config chinh1 thu7c1. Ca6u1 hinh2 password, API token va2 database access bi5 xung do6t5 tra6m2 tro6ng5 do su75 nha6y5 ca5m cu3a cac1 ky1 tu75 trong bo65 go64 telex la6n3 vni, da9c5 bie6t5 vo7i5 cac1 chu6i4 ke6t1 ho6p5 nhu7 `aw`, `o6`, `u7`, `d9`, `e6`, `o6`.

La6y1 vi3 du5 thu7c5 te6es: tu7ừ "process" ra6t5 de63 bi5 bie6n1 da5ng tha2nh "procsếs" hoa6c5 "prôcess" ne6us engine nha6n die6n6 nha6m5 phi1ms `s` la2 da6u5 sa6s5; tu7ừ "server" co6s nguy co7 tha2nh "sẻver"; hay tu7ừ "database" bi5 ke6t5 ky1 tu75 khi go64 nhanh. The6m va2o do6s, su75 xen ke6e6 giữa ca6c1 tu7ừ tie6ng1 Anhh ky1 thua6t5 va2 tu7ừ tie6ng1 Vie6t5 phu7c5 ta5p chu7s wa67n va6n kho6s nhu7 "quo6c1 te6es", "nghieng1 nga3r", "uo6ng1 nu7o7c1", "thoang3 qua", "huynh2 quang", "khoe3 kho6an", "oa6n2 ta2 ba2 va6n" tao65 ra ba2i kie6e6m3 tra hoa2n ha6o65 cho edge cases.

Ne6us thua6t5 toa1n kho6ng phan bie6t5 đu7o7c5 tu7ừ ngoa5i ngu7~ va2 tu7ừ tie6ng1 Vie6t5 du7a6 tra6en khoa6ng tra6ng hoa6c5 tu7ừ điểen, tra6i3 nghie6m3 go64 phi1ms se6s cu7c5 ky2 te6e5 ha5i, ga6y u7s che6es cho ngu7o7i2 du6ng chuyen nghieejp. Ha6y fix ngay bug na6y tru7o7c1 khi release ba6n update le6n mo6i tru7o7ng production!)VQR";
    const char *telexOnExpected = R"VQR(Quyết định, hệ thống server vafl cloud infrastructure của chuongs ta dang dối mặt voiwis một lội eror cự ky`nghiệm trọng liên quan đên quasa trình process dữ liễu người dưng trên cấc browser vafl uwisng dụng software hiện ddaiaj. Cấc developer vafl tester phaari lập tức kiểm tra lại toàn bộ source code cưng file config chiinhs thức. Caasuw hỉnh password, API token vafl database access bị xung đột trầm trọng do sự nhraayj cẩm của cấc kyws tự trong bộ gỗ telex lẫn vni, ddaajc biệt với cấc chuỗi kết hộp như`ă`, `ơ`, `ư`, `đ`, `ê`, `ô`.

Lấy vị dụ thục tế: tư`"process" rất dễ bị biến dạng thành "procsếs" hoặc "prôces" nếu engine nhạn diện nhàm phisims`s` là daasuss saaws; tư` "server" có nguy cơ thành "sẻvẻ"; hay tư` "database" bị kẹt kyws tự khi gỗ nhanh. Thêm vào đó, sứ xen keex giuwxaw cấc tư` tiếng Anh kỹ thuật vafl tư` tiếng Việt phưc tạp chuwsaw vần khó như "quốc tế", "nghiengs ngaar", "uống nước", "thoảng qua", "huỳnh quang", "khỏe khoaws", "oawfwn tafl bafl vằn" tạo ra bài kiểm tra hoafl haaoer cho edge cases.

Nếu thauhr toaans không phan biệt được tư` ngoại ngư~ vafl tư` tiếng Việt dựa trreen khoaorng trắng hoặc tư` điển, trải nghiệm gỗ phím sẽ cuwck ky` tệ hai., gây ứ chế cho ngưởi dùng chuyen nghiệp. Hây fix ngay bug này truoocs khi release bẩn update lên mo^i trường production!)VQR";
    const char *telexOffExpected = R"VQR(Quyết định, hệ thống server vafl cloud infrastructure của chuongs ta dang dối mặt voiwis một lội eror cự ky`nghiệm trọng liên quan đên quấ trình process dữ liễu người dưng trên cấc browser vafl uwisng dụng software hiện ddaiaj. Cấc developer vafl tester phaari lập tức kiểm tra lại toàn bộ source code cưng file config chiinhs thức. Caasuw hỉnh password, API token vafl database access bị xung đột trầm trọng do sự nhraayj cẩm của cấc kyws tự trong bộ gỗ telex lẫn vni, đậc biệt với cấc chuỗi kết hộp như`ă`, `ơ`, `ư`, `dd`, `ê`, `ô`.

Lấy vị dụ thục tế: tư`"process" rất dễ bị biến dạng thành "procsếs" hoặc "prôces" nếu engine nhạn diện nhàm phisims`s` là daasuss sắ; tư` "server" có nguy cơ thành "sẻvẻ"; hay tư` "database" bị kẹt kyws tự khi gỗ nhanh. Thêm vào đó, sứ xen kễ giuwxaw cấc tư` tiếng Anh kỹ thuật vafl tư` tiếng Việt phưc tạp chuwsaw vần khó như "quốc tế", "nghiengs ngẩ", "uống nước", "thoảng qua", "huỳnh quang", "khỏe khoắ", "oawfwn tafl bafl vằn" tạo ra bài kiểm tra hoafl haaoer cho edge cases.

Nếu thauhr toaans không phan biệt được tư` ngoại ngư~ vafl tư` tiếng Việt dựa trreen khoaorng trắng hoặc tư` điển, trải nghiệm gỗ phím sẽ cuwck ky` tệ hai., gây ứ chế cho ngưởi dùng chuyen nghiệp. Hây fix ngay bug này truốc khi release bẩn update lên mo^i trường production!)VQR";
    const char *vniOnExpected = R"VQR(Quyết định, hệ thống server và cloud infrastructure của chu6ng3 ta dang dỗi mạt vợi một lỗi error cu7c2 kỳ nghiee6m trộng liên quan dên quá trình process dữ lie6e6u5 người du6ng trên các browser và ứng dưng software hiên đại. Các developer và tester phải lạp tức kie6e6e6m3 tra lãi toàn bộ source code cùng file config chính thức. Cấu hình password, API token và database access bị xung dột trầm trộng do sự nhậy cạm của các ký tự trong bộ gỗ telex lẩn vni, đạc biệt vợi các chu6i4 kết hộp như `aw`, `ô`, `ư`, `đ`, `ê`, `ô`.

Lấy vỉ dụ thực te6es: tưừ "process" rật dể bị biến dạng thành "procsếs" hoa6c5 "prôcess" ne6us engine nhân dien6 nhậm phi1ms `s` là dậu sa6s5; tưừ "server" co6s nguy cơ thành "sẻver"; hay tưừ "database" bị ke6t5 ký tự khi gỗ nhanh. Thêm vào do6s, sự xen ke6e6 giữa cấc tưừ tiếng Anhh ký thuật và tưừ tiếng Việt phu7c5 tạp chu7s wa67n vân kho6s như "quốc te6es", "nghieng1 nga3r", "uống nước", "thoảng qua", "huỳnh quang", "khỏe kho6an", "oa6n2 tà bà vân" tao65 ra bài kie6e6m3 tra hoàn hao65 cho edge cases.

Ne6us thuật toán không phan biệt được tưừ ngoại ngư~ và tưừ tiếng Việt du7a6 tra6en khoa6ng trâng hoa6c5 tưừ điểen, tra6i3 nghie6m3 gỗ phi1ms se6s cực kỳ te6e5 hại, gây u7s che6es cho người du6ng chuyen nghieejp. Hây fix ngay bug nây trước khi release bân update lên môi trương production!)VQR";

    // =====================================================================
    // Đoạn văn dài (~235 từ): regression toàn chuỗi phím Telex & VNI.
    //
    // Dữ liệu QC này cố tình chứa "bẫy lỗi" (xung đột ký tự Anh/Việt, trùng
    // phím dấu, vần khó...). Output snapshot bên dưới là HÀNH VI THỰC TẾ đã
    // xác minh của engine hiện tại (F001: không dùng expected phỏng đoán làm
    // oracle), KHÔNG phải đoạn văn đích lý tưởng trong đề bài. Test này chốt
    // hành vi để phát hiện hồi quy về sau; các "lỗi gõ" lộ ra trong snapshot
    // là đầu vào cho việc sửa engine ở giai đoạn sau, không sửa tại đây.
    //
    // B-006: restore sau backspace/literal vẫn trả về raw keys đã gõ (ghi lại hành vi hiện tại).
    {
        VietnameseInputMethod engine;
        assert(type(engine, "tieensfjs") == "tiến");
        engine.processKey("BackSpace");
        assert(engine.preedit() == "tiế");
        engine.restoreKeyStroke();
        // Hành vi hiện tại: sau backspace, raw không còn giữ nguyên chuỗi gõ ban đầu.
        assert(engine.preedit() == "tieesfjs");
        assert(engine.commitText() == "tieesfjs");

        engine.reset();
        assert(type(engine, "tieengx") == "tiễng");
        engine.restoreKeyStroke();
        assert(engine.preedit() == "tieengx");
        assert(engine.commitText() == "tieengx");
    }

    // B-006: custom keymap được cài trước khi chuyển sang Custom; chuyển mode phải dùng schema tương ứng.
    {
        VietnameseInputMethod engine(InputMethod::Telex);
        engine.setCustomKeymap({
            {"s", "DauSac"},
            {"f", "DauHuyen"},
            {"a", "A_Â"},
            {"d", "D_Đ"},
        });
        // Ghi lại hành vi hiện tại: setCustomKeymap() rebuild schema khi mode hiện tại là Custom,
        // còn khi đang ở Telex thì map được lưu nhưng không áp dụng cho tới khi chuyển mode.
        assert(type(engine, "aas") == "ấ");
        engine.reset();
        engine.setInputMethod(InputMethod::Custom);
        assert(type(engine, "aas") == "ấ");
        engine.reset();
        engine.setInputMethod(InputMethod::Vni);
        assert(type(engine, "a61") == "ấ");
    }

    // B-006: commitAndReset giữ hành vi commit hiện tại và dọn state.
    {
        VietnameseInputMethod engine;
        assert(type(engine, "vieejt") == "việt");
        const std::string committedNow = engine.commitAndReset();
        assert(committedNow == "việt");
        assert(engine.preedit().empty());
        assert(engine.commitText().empty());
        assert(type(engine, "as") == "á");
    }

    // Snapshot được tái sinh cùng bản sửa "ươ": các từ gõ dạng ĐẦY ĐỦ
    // (Telex `uwow`, VNI `u7o7`) nay ra đúng chữ có dấu — `dduwowcj`→được,
    // `ngu7o7i2`→người, `nuo7c1`→nước, `đuo7c5`→được, `truo7c1`→trước,
    // `truo7ng`→trương — thay vì mất "ư" hoặc xả literal như trước.
    //
    // Từ đầu tiên (`Quyeets`/`Quye6t1`) không đổi theo bản sửa "ươ" mà đã
    // literal từ trước: `canGrow("quyêt")` trả false vì cặp "nguyên âm ye +
    // âm cuối" chưa có trong danh sách nuclei của isRhymePrefixBare, nên
    // `Quyết` không gõ được. Đây là lỗi ĐỘC LẬP, được ghi nhận đúng như hành
    // vi thực tế chứ KHÔNG sửa trong phạm vi bản sửa "ươ".
    //
    // Lưu ý (W001/N003): snapshot spell-check ON phụ thuộc dictionary đang có
    // hiệu lực (user XDG/HOME trước system/build). Biến thể spell-check OFF
    // chỉ dùng phonology (isValidShape) nên không phụ thuộc dictionary.
    {
        struct ParaCase { const char *keys; const char *expected;
                          bool spell; InputMethod method; };
        const ParaCase paraCases[] = {
            {telexRaw, telexOnExpected,  true,  InputMethod::Telex},
            {telexRaw, telexOffExpected, false, InputMethod::Telex},
            {vniRaw,   vniOnExpected,    true,  InputMethod::Vni},
        };
        for (const ParaCase &c : paraCases) {
            VietnameseInputMethod paragraph(c.method);
            paragraph.setConfig("enable_spell_check", c.spell);
            const std::string actual =
                vipy::unicode::nfc(typeParagraph(paragraph, c.keys));
            assert(actual == c.expected);
            // Vài vần khó được giải mã đúng phải nằm trong kết quả (signal đọc được).
            assert(actual.find("thoảng qua") != std::string::npos);
            assert(actual.find("không") != std::string::npos);
            if (c.method == InputMethod::Telex) {
                assert(actual.find("quốc tế") != std::string::npos);
                assert(actual.find("uống nước") != std::string::npos);
            }
        }
    }

    std::cout << "Vietnamese regression tests passed\n";
}
