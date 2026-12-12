#include "syllable_dict.hpp"
#include "data_paths.hpp"
#include "tone_tables.hpp"
#include "unicode.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace vipy::vietnamese {

namespace {

std::string normalizeConfigDir(std::string_view configDir) {
    if (configDir.empty()) {
        return {};
    }
    return std::filesystem::path(configDir).lexically_normal().string();
}

} // namespace

SyllableDict &SyllableDict::sharedInstance(std::string_view initialUserConfigDir) {
    static SyllableDict d(initialUserConfigDir);
    const std::string requested = normalizeConfigDir(initialUserConfigDir);
    const std::string initial = [&] {
        std::scoped_lock lock(d.statusMutex_);
        return d.status_.initialConfigDir;
    }();
    if (!requested.empty() && requested != initial) {
        d.recordIgnoredConfigDir(initialUserConfigDir);
    }
    return d;
}

SyllableDict::SyllableDict(std::string_view userConfigDir) {
    status_.initialConfigDir = normalizeConfigDir(userConfigDir);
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
    DictLoadStatus status;
    status.initialConfigDir = normalizeConfigDir(userConfigDir);

    for (const auto &path : dictCandidates(userConfigDir)) {
        status.triedPaths.push_back(path.string());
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
        status.loaded = true;
        status.loadedPath = path.string();
        status.wordCount = words_.size();
        break; // Chỉ đọc file từ candidate đầu tiên hợp lệ
    }

    for (const auto &w : words_) {
        toneStrippedWords_.insert(tone_tables::stripToneNfc(w));
    }

    std::scoped_lock lock(statusMutex_);
    status.ignoredDifferentConfigDir = status_.ignoredDifferentConfigDir;
    status.ignoredConfigDir = status_.ignoredConfigDir;
    status_ = std::move(status);
}

DictLoadStatus SyllableDict::loadStatus() const {
    std::scoped_lock lock(statusMutex_);
    return status_;
}

void SyllableDict::recordIgnoredConfigDir(std::string_view configDir) {
    const std::string ignored = normalizeConfigDir(configDir);
    std::scoped_lock lock(statusMutex_);
    if (ignored.empty() || ignored == status_.initialConfigDir ||
        status_.ignoredDifferentConfigDir) {
        return;
    }
    status_.ignoredDifferentConfigDir = true;
    status_.ignoredConfigDir = ignored;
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
