#pragma once

#include <cstddef>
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
};

class SyllableDict {
public:
    static SyllableDict &instance(std::string_view userConfigDir = {});
    bool available() const { return !words_.empty(); }
    bool isValidWord(const std::string &) const;
    const DictLoadStatus &loadStatus() const { return status_; }
private:
    explicit SyllableDict(std::string_view userConfigDir);
    void load(std::string_view userConfigDir);
    std::unordered_set<std::string> words_, toneStrippedWords_;
    DictLoadStatus status_;
};
} // namespace vipy::vietnamese
