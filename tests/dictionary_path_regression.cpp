#include "vietnamese/syllable_dict.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>

using vipy::vietnamese::SyllableDict;

int main(int argc, char **argv) {
    if (argc != 2 || (std::string(argv[1]) != "xdg" &&
                      std::string(argv[1]) != "home" &&
                      std::string(argv[1]) != "missing" &&
                      std::string(argv[1]) != "shared-instance")) {
        std::cerr << "Usage: vipy-dictionary-path-regression "
                     "<xdg|home|missing|shared-instance>\n";
        return 2;
    }

    const std::string mode = argv[1];
    const auto root = std::filesystem::temp_directory_path() /
                      ("vipy-dictionary-path-" + std::to_string(getpid()) +
                       "-" + mode);
    if (!std::filesystem::create_directory(root)) {
        std::cerr << "Cannot create isolated test directory: " << root << '\n';
        return 2;
    }

    const auto home = root / "home";
    const auto config = mode == "xdg" ? root / "xdg" : home / ".config";
    const auto userData = config / "fcitx5-vipy/data";
    std::filesystem::create_directories(userData);
    if (mode != "missing") {
        std::ofstream dictionary(userData / "vietnamese.cm.dict");
        if (!dictionary || !(dictionary << "zoqcustom\n")) {
            std::cerr << "Cannot create isolated user dictionary\n";
            std::filesystem::remove_all(root);
            return 2;
        }
    }

    if (setenv("HOME", home.c_str(), 1) != 0 ||
        unsetenv("FCITX_TELEX_DICT") != 0) {
        std::cerr << "Cannot configure isolated dictionary test environment\n";
        std::filesystem::remove_all(root);
        return 2;
    }
    if (mode == "missing") {
        const auto missingDictionary = root / "does-not-exist.dict";
        if (setenv("FCITX_TELEX_DICT", missingDictionary.c_str(), 1) != 0 ||
            unsetenv("XDG_CONFIG_HOME") != 0) {
            std::cerr << "Cannot configure missing-dictionary test\n";
            std::filesystem::remove_all(root);
            return 2;
        }
    } else if (mode == "xdg") {
        if (setenv("XDG_CONFIG_HOME", config.c_str(), 1) != 0) {
            std::cerr << "Cannot set XDG_CONFIG_HOME\n";
            std::filesystem::remove_all(root);
            return 2;
        }
    } else if (unsetenv("XDG_CONFIG_HOME") != 0) {
        std::cerr << "Cannot unset XDG_CONFIG_HOME\n";
        std::filesystem::remove_all(root);
        return 2;
    }

    if (mode == "shared-instance") {
        const auto &first = SyllableDict::sharedInstance(config.string());
        const auto &second = SyllableDict::sharedInstance((root / "other-config").string());
        const auto status = second.loadStatus();
        const bool validResult =
            &first == &second && first.available() && first.isValidWord("zoqcustom") &&
            !first.isValidWord("sạc") &&
            status.ignoredDifferentConfigDir &&
            status.initialConfigDir == std::filesystem::path(config.string()).lexically_normal().string() &&
            status.ignoredConfigDir == std::filesystem::path((root / "other-config").string()).lexically_normal().string();

        std::error_code error;
        std::filesystem::remove_all(root, error);
        if (error) {
            std::cerr << "Cannot remove isolated dictionary test directory: "
                      << error.message() << '\n';
            return 2;
        }
        if (!validResult) {
            std::cerr << "Shared dictionary instance behavior did not match\n";
            return 1;
        }
        return 0;
    }

    const auto &dict = SyllableDict::sharedInstance();
    const bool validResult =
        mode == "missing"
            ? !dict.available() && dict.isValidWord("notindict")
            : dict.available() && dict.isValidWord("zoqcustom") &&
                  !dict.isValidWord("sạc");
    std::error_code error;
    std::filesystem::remove_all(root, error);
    if (error) {
        std::cerr << "Cannot remove isolated dictionary test directory: "
                  << error.message() << '\n';
        return 2;
    }

    if (!validResult) {
        std::cerr << "Dictionary path behavior did not match test mode\n";
        return 1;
    }
}
