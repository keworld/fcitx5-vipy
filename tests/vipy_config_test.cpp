#include "engine/vipy_config.hpp"

#include <fcitx-config/rawconfig.h>

#include <iostream>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string &message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

} // namespace

int main() {
    vipy::VipyConfig config;

    // Defaults must reproduce the pre-v1.2.0 behaviour.
    check(*config.inputMethod == vipy::InputMethod::Telex,
          "default input method is Telex");
    check(*config.enableLoneW, "default lone w is on");
    check(*config.enableSpellCheck, "default spell check is on");
    check(*config.enableMacro, "default macro is on");
    check(*config.enableAutoDecompose, "default auto decompose is on");
    check(!*config.enableModernStyle, "default modern style is off");
    check(*config.enableFreeMarking, "default free marking is on");
    check(*config.enableAutoNonVnRestore, "default auto non-VN restore is on");
    check(*config.outputCharset == "Unicode", "default charset is Unicode");
    check(*config.enableDisplayUnderline, "default display underline is on");
    check(*config.enableCapitalizeMacro, "default capitalize macro is on");

    // The five legacy keys keep loading unchanged.
    fcitx::RawConfig legacy;
    legacy.setValueByPath("InputMethod", "VNI");
    legacy.setValueByPath("EnableLoneW", "False");
    legacy.setValueByPath("EnableSpellCheck", "False");
    legacy.setValueByPath("EnableMacro", "False");
    legacy.setValueByPath("EnableAutoDecompose", "False");
    config.load(legacy, true);

    check(*config.inputMethod == vipy::InputMethod::Vni,
          "legacy InputMethod loads");
    check(!*config.enableLoneW, "legacy EnableLoneW loads");
    check(!*config.enableSpellCheck, "legacy EnableSpellCheck loads");
    check(!*config.enableMacro, "legacy EnableMacro loads");
    check(!*config.enableAutoDecompose, "legacy EnableAutoDecompose loads");

    // Newly added options remain at their behaviour-preserving defaults.
    check(!*config.enableModernStyle, "legacy load leaves modern style off");
    check(*config.enableFreeMarking, "legacy load leaves free marking on");
    check(*config.enableAutoNonVnRestore,
          "legacy load leaves auto non-VN restore on");
    check(*config.outputCharset == "Unicode",
          "legacy load leaves charset Unicode");

    if (failures != 0) {
        std::cerr << failures << " config check(s) failed\n";
        return 1;
    }
    std::cout << "vipy config: all checks passed\n";
    return 0;
}
