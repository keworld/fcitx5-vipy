#pragma once

#include <string>
#include <unordered_set>

namespace vipy::vietnamese {
class SyllableDict {
public:
    static SyllableDict &instance();
    bool available() const { return !words_.empty(); }
    bool isValidPrefix(const std::string &) const;
    bool isValidWord(const std::string &) const;
private:
    SyllableDict();
    void load();
    void buildPrefixes();
    std::unordered_set<std::string> words_, toneStrippedWords_, prefixes_;
};
} // namespace vipy::vietnamese
