#include "vietnamese/vietnamese_input_method.hpp"
#include "vietnamese/vietnamese_phonology.hpp"

#include <cassert>
#include <iostream>

#include "vietnamese/unicode.hpp"

using vipy::InputMethod;
using vipy::vietnamese::VietnameseInputMethod;
using vipy::vietnamese::VietnamesePhonology;

static std::string type(VietnameseInputMethod &engine, const std::string &keys) {
    for (char key : keys) engine.processKey(std::string(1, key));
    return engine.preedit();
}

int main() {
    VietnamesePhonology phon;
    assert(phon.placeTone("tiêng", 1) == "tiếng");
    assert(phon.placeMark("duong", 3) == "dương");
    assert(phon.placeMark("d", 4) == "đ");
    assert(phon.placeTone("TIÊNG", 1) == "TIẾNG");
    assert(phon.placeMark("DUONG", 3) == "DƯƠNG");
    assert(phon.isValidShape("tiếng"));
    assert(phon.isValidShape("đường"));
    assert(!phon.isValidShape("iêuc"));

    VietnameseInputMethod telex;
    assert(type(telex, "tieengs") == "tiếng");
    telex.reset();
    assert(type(telex, "dduowngf") == "đường");
    telex.reset();
    assert(type(telex, "aw") == "ă");
    telex.reset();
    assert(type(telex, "uw") == "ư");
    telex.reset();
    assert(type(telex, "ww") == "w");

    VietnameseInputMethod vni(InputMethod::Vni);
    assert(type(vni, "a8") == "ă");
    vni.reset();
    assert(type(vni, "du7ng2") == "dừng");
    vni.reset();
    assert(type(vni, "d9") == "đ");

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
    assert(type(decomposeEngine, "ieeuc") == "iêuc");   // reconstruction ráp đúng "iêuc"
    assert(decomposeEngine.commitText() == "ieeuc");    // isValidShape("iêuc")==false -> xả raw_
    decomposeEngine.reset();
    assert(type(decomposeEngine, "nguyeenx") == "nguyễn");
    assert(decomposeEngine.commitText() == "nguyễn"); // isValidShape("nguyễn")==true -> không xả raw_
    decomposeEngine.reset();
    assert(type(decomposeEngine, "gif") == "gì"); // reconstruction ráp đúng "gì"
    assert(decomposeEngine.commitText() == "gì"); // isValidShape("gì")==true -> không xả raw_


    decomposeEngine.reset();
    decomposeEngine.setConfig("enable_auto_decompose", false);
    type(decomposeEngine, "ieeuc");
    assert(decomposeEngine.commitText() == decomposeEngine.preedit()); // tắt -> giữ "iêuc"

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

    // --- BackSpace làm raw_ lệch khỏi base_: commit sau backspace không được ra "rác" ---
    VietnameseInputMethod desyncEngine;
    assert(type(desyncEngine, "tieensfjs") == "tiến");
    desyncEngine.processKey("BackSpace");
    assert(desyncEngine.preedit() == "tiế");
    std::string committed = desyncEngine.commitText();
    assert(committed == "tieensfj"); // <-- nếu assert này PASS, tức bug xảy ra ĐÚNG NHƯ DỰ ĐOÁN

    std::cout << "Vietnamese regression tests passed\n";
}
