#include "vietnamese/macro.hpp"
#include "vietnamese/vietnamese_input_method.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unordered_map>

using vipy::InputMethod;
using vipy::vietnamese::VietnameseInputMethod;
using vipy::vietnamese::applyMacro;

namespace {

int failures = 0;

void check(bool condition, const char *message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

void checkEqual(const std::string &actual, const std::string &expected,
                const char *message) {
    if (actual != expected) {
        std::cerr << "FAIL: " << message << "\n  expected: [" << expected
                  << "]\n  actual:   [" << actual << "]\n";
        ++failures;
    }
}

std::string type(VietnameseInputMethod &engine, const std::string &keys) {
    for (char key : keys) {
        engine.processKey(std::string(1, key));
    }
    return engine.preedit();
}

} // namespace

int main() {
    // --- capitalizeMacro: all-lower/all-upper triggers adjust the macro ---
    {
        const std::unordered_map<std::string, std::string> macros = {
            {"vn", "Việt Nam"}};
        checkEqual(applyMacro("vn", macros), "việt nam",
                   "lowercase macro trigger lowercases replacement");
        checkEqual(applyMacro("VN", macros), "VIỆT NAM",
                   "uppercase macro trigger uppercases replacement");
        checkEqual(applyMacro("Vn", macros), "Việt Nam",
                   "mixed-case macro trigger keeps replacement");
        checkEqual(applyMacro("vn", macros, true, false), "Việt Nam",
                   "capitalize disabled keeps replacement");
        checkEqual(applyMacro("vn", macros, false, true), "vn",
                   "macro disabled leaves text untouched");
    }

    // The option is wired through VietnameseInputMethod::commitText.
    {
        const auto path = std::filesystem::temp_directory_path() /
                          "vipy-macro-capitalize-test.txt";
        {
            std::ofstream file(path);
            file << "vn=Việt Nam\n";
        }

        VietnameseInputMethod engine;
        engine.setMacroFile(path.string());
        checkEqual(type(engine, "vn"), "vn", "preedit stays raw before commit");
        checkEqual(engine.commitText(), "việt nam",
                   "lowercase macro trigger via commit");
        engine.reset();

        checkEqual(type(engine, "VN"), "VN", "uppercase preedit");
        checkEqual(engine.commitText(), "VIỆT NAM",
                   "uppercase macro trigger via commit");
        engine.reset();

        engine.setConfig("enable_capitalize_macro", false);
        checkEqual(type(engine, "vn"), "vn", "preedit after option change");
        checkEqual(engine.commitText(), "Việt Nam",
                   "capitalize option disabled via commit");

        std::filesystem::remove(path);
    }

    // --- custom keymap: bamboo-style definitions drive a Custom schema ---
    {
        VietnameseInputMethod engine(InputMethod::Custom);
        engine.setCustomKeymap({
            {"s", "DauSac"},
            {"f", "DauHuyen"},
            {"a", "A_Â"},
            {"d", "D_Đ"},
        });

        checkEqual(type(engine, "aas"), "ấ", "custom keymap tone + hat");
        engine.reset();
        checkEqual(type(engine, "dd"), "đ", "custom keymap dash");
        engine.reset();
        checkEqual(type(engine, "af"), "à", "custom keymap tone only");
        engine.reset();

        // Switching away from Custom must use the normal Telex schema again.
        engine.setInputMethod(InputMethod::Telex);
        checkEqual(type(engine, "vieejt"), "việt",
                   "telex works after custom keymap");
    }

    // --- restoreKeyStroke: put the literal keys back into the preedit ---
    {
        VietnameseInputMethod engine;
        checkEqual(type(engine, "vieejt"), "việt", "word before restore");
        checkEqual(engine.commitText(), "việt", "commit before restore");
        engine.restoreKeyStroke();
        checkEqual(engine.preedit(), "vieejt", "restored literal keystrokes");
        checkEqual(engine.commitText(), "vieejt", "commit after restore");
    }

    if (failures != 0) {
        std::cerr << failures << " bamboo parity check(s) failed\n";
        return 1;
    }
    std::cout << "vipy bamboo parity: all checks passed\n";
    return 0;
}
