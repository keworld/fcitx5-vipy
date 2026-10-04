#pragma once

#include <string>
#include <vector>

namespace vipy::vietnamese {

class VietnamesePhonology {
public:
    bool isConsonant(const std::string &) const;
    bool isVowel(const std::string &) const;
    bool isOnsetPrefix(const std::string &) const;
    bool isNucleusPrefix(const std::string &) const;
    bool isRhymePrefix(const std::string &) const;
    bool isValidShape(const std::string &) const;
    bool canGrow(const std::string &) const;
    bool hasVowel(const std::string &) const;
    bool canPlaceMark(const std::string &, int) const;
    std::string getFinalConsonant(const std::string &) const;

    std::string stripTone(const std::string &) const;
    std::string stripMark(const std::string &, int) const;
    std::string bare(const std::string &) const;
    std::string reconstruction(const std::string &) const;
    int wordTone(const std::string &) const;
    std::vector<int> wordMark(const std::string &) const;
    std::string placeTone(const std::string &, int) const;
    std::string placeMark(const std::string &, int) const;
    std::vector<std::string> vowelComponents(const std::string &) const;
    int markPosition(const std::string &, int) const;

private:
    std::string vowelOf(const std::string &) const;
    int validToneIndex(const std::string &) const;
    std::string transformTone(const std::string &, int) const;
    std::string transformMark(const std::string &, int) const;
};

} // namespace vipy::vietnamese
