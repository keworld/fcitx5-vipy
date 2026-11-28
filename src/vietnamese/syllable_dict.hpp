#pragma once

#include <string>
#include <string_view>
#include <unordered_set>

namespace vipy::vietnamese {
class SyllableDict {
public:
    static SyllableDict &instance(std::string_view userConfigDir = {});
    bool available() const { return !words_.empty(); }
    bool isValidWord(const std::string &) const;
private:
    explicit SyllableDict(std::string_view userConfigDir);
    void load(std::string_view userConfigDir);
    std::unordered_set<std::string> words_, toneStrippedWords_;
};
} // namespace vipy::vietnamese
