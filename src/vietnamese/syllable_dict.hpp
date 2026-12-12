#pragma once

#include <cstddef>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace vipy::vietnamese {

struct DictLoadStatus {
    bool loaded = false;
    std::string loadedPath;
    std::vector<std::string> triedPaths;
    std::size_t wordCount = 0;
    std::string initialConfigDir;
    bool ignoredDifferentConfigDir = false;
    std::string ignoredConfigDir;
};

class SyllableDict {
public:
    // Returns the process-wide singleton. Only the first call's config dir is
    // used to resolve/load the dictionary; later calls keep the first-loaded
    // dictionary and record a diagnostic when a different dir is passed.
    static SyllableDict &sharedInstance(std::string_view initialUserConfigDir = {});
    bool available() const { return !words_.empty(); }
    bool isValidWord(const std::string &) const;
    DictLoadStatus loadStatus() const;

private:
    explicit SyllableDict(std::string_view userConfigDir);
    void load(std::string_view userConfigDir);
    void recordIgnoredConfigDir(std::string_view configDir);

    std::unordered_set<std::string> words_, toneStrippedWords_;
    mutable std::mutex statusMutex_;
    DictLoadStatus status_;
};
} // namespace vipy::vietnamese
