#include "syllable_dict.hpp"
#include "data_paths.hpp"
#include "tone_tables.hpp"
#include "unicode.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace vipy::vietnamese {

SyllableDict &SyllableDict::instance(std::string_view userConfigDir) {
    static SyllableDict d(userConfigDir);
    return d;
}

SyllableDict::SyllableDict(std::string_view userConfigDir) {
    load(userConfigDir);
}

namespace {

// Separate resolver: dictionary lookup keeps its own priority chain
// (FCITX_TELEX_DICT > user config > system/build) and is not shared with the
// macro resolver.
std::vector<std::filesystem::path> dictCandidates(std::string_view userConfigDir) {
    std::vector<std::filesystem::path> candidates;
    const char *configured = std::getenv("FCITX_TELEX_DICT");

    if (configured) {
        candidates.emplace_back(configured);
        if (!std::filesystem::path(configured).is_absolute()) {
            candidates.emplace_back(std::filesystem::path(VIPY_DATA_DIR) / configured);
        }
        return candidates;
    }

    std::filesystem::path config;
    if (!userConfigDir.empty()) {
        config = std::filesystem::path(userConfigDir);
    } else if (const char *xdgConfigHome = std::getenv("XDG_CONFIG_HOME");
               xdgConfigHome && *xdgConfigHome) {
        config = xdgConfigHome;
    } else if (const char *home = std::getenv("HOME"); home && *home) {
        config = std::filesystem::path(home) / ".config";
    }
    if (!config.empty()) {
        candidates.emplace_back(config /
                                std::string(data_paths::appDataSubdir) /
                                std::string(data_paths::dictFileName));
    }

    const std::vector<std::filesystem::path> defaults = {
        std::filesystem::path(VIPY_DATA_DIR) / std::string(data_paths::dictFileName),
        std::filesystem::path(VIPY_SOURCE_DATA_DIR) / std::string(data_paths::dictFileName),
        std::filesystem::path(VIPY_SOURCE_DICT_DIR) / std::string(data_paths::dictFileName)
    };
    candidates.insert(candidates.end(), defaults.begin(), defaults.end());
    return candidates;
}

} // namespace

void SyllableDict::load(std::string_view userConfigDir) {
    for (const auto &path : dictCandidates(userConfigDir)) {
        status_.triedPaths.push_back(path.string());
        std::ifstream f(path);
        if (!f) continue;

        std::string line;
        bool first = true;

        while (std::getline(f, line)) {
            if (first && line.find_first_not_of("0123456789") == std::string::npos) {
                first = false;
                continue;
            }
            first = false;

            auto slash = line.find('/');
            if (slash != std::string::npos) {
                line.resize(slash);
            }

            line = unicode::lower(line);
            if (!line.empty()) {
                words_.insert(line);
            }
        }
        status_.loaded = true;
        status_.loadedPath = path.string();
        status_.wordCount = words_.size();
        break; // Chỉ đọc file từ candidate đầu tiên hợp lệ
    }

    for (const auto &w : words_) {
        toneStrippedWords_.insert(tone_tables::stripToneNfc(w));
    }
}

bool SyllableDict::isValidWord(const std::string &s) const {
    auto w = unicode::lower(s);
    if (w.empty() || words_.empty() || words_.count(w)) {
        return true;
    }

    // F-10: NFC code points are checked directly against the shared tone set;
    // no per-call string building and no toUtf8() temporary per code point.
    for (char32_t cp : unicode::fromUtf8(w)) {
        if (tone_tables::isNfcTone(cp)) {
            return false;
        }
    }

    return toneStrippedWords_.count(tone_tables::stripToneNfc(w));
}

} // namespace vipy::vietnamese
