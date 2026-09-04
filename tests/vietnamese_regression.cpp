#include "vietnamese/vietnamese_input_method.hpp"
#include "vietnamese/vietnamese_phonology.hpp"

#include <cassert>
#include <iostream>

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

    std::cout << "Vietnamese regression tests passed\n";
}
