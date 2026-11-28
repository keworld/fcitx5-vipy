#pragma once

#include "unicode.hpp"

#include <array>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace vipy::vietnamese::tone_tables {

// NFD representation: combining marks in tone-number order (1..5).
// Used by phonology; never feed NFC input to this table without nfd() first.
inline constexpr std::array<char32_t, 5> nfdCombining = {
    U'\u0301', U'\u0300', U'\u0309', U'\u0303', U'\u0323'
};

// NFC representation: precomposed tone -> base vowel.
// Used by the spell-check dictionary; its input stays NFC end to end.
inline const std::unordered_map<char32_t, char32_t> nfcToBase = {
    {U'á', U'a'}, {U'à', U'a'}, {U'ả', U'a'}, {U'ã', U'a'}, {U'ạ', U'a'},
    {U'ắ', U'ă'}, {U'ằ', U'ă'}, {U'ẳ', U'ă'}, {U'ẵ', U'ă'}, {U'ặ', U'ă'},
    {U'ấ', U'â'}, {U'ầ', U'â'}, {U'ẩ', U'â'}, {U'ẫ', U'â'}, {U'ậ', U'â'},
    {U'é', U'e'}, {U'è', U'e'}, {U'ẻ', U'e'}, {U'ẽ', U'e'}, {U'ẹ', U'e'},
    {U'ế', U'ê'}, {U'ề', U'ê'}, {U'ể', U'ê'}, {U'ễ', U'ê'}, {U'ệ', U'ê'},
    {U'í', U'i'}, {U'ì', U'i'}, {U'ỉ', U'i'}, {U'ĩ', U'i'}, {U'ị', U'i'},
    {U'ó', U'o'}, {U'ò', U'o'}, {U'ỏ', U'o'}, {U'õ', U'o'}, {U'ọ', U'o'},
    {U'ố', U'ô'}, {U'ồ', U'ô'}, {U'ổ', U'ô'}, {U'ỗ', U'ô'}, {U'ộ', U'ô'},
    {U'ớ', U'ơ'}, {U'ờ', U'ơ'}, {U'ở', U'ơ'}, {U'ỡ', U'ơ'}, {U'ợ', U'ơ'},
    {U'ú', U'u'}, {U'ù', U'u'}, {U'ủ', U'u'}, {U'ũ', U'u'}, {U'ụ', U'u'},
    {U'ứ', U'ư'}, {U'ừ', U'ư'}, {U'ử', U'ư'}, {U'ữ', U'ư'}, {U'ự', U'ư'},
    {U'ý', U'y'}, {U'ỳ', U'y'}, {U'ỷ', U'y'}, {U'ỹ', U'y'}, {U'ỵ', U'y'}
};

// Precomputed NFC tone set, derived from the same map (no per-call building).
inline const std::unordered_set<char32_t> nfcTones = [] {
    std::unordered_set<char32_t> result;
    result.reserve(nfcToBase.size());
    for (const auto &entry : nfcToBase) {
        result.insert(entry.first);
    }
    return result;
}();

inline bool isNfcTone(char32_t cp) {
    return nfcTones.find(cp) != nfcTones.end();
}

inline std::string stripToneNfc(const std::string &s) {
    auto x = unicode::fromUtf8(s);
    for (auto &cp : x) {
        if (const auto it = nfcToBase.find(cp); it != nfcToBase.end()) {
            cp = it->second;
        }
    }
    return unicode::toUtf8(x);
}

} // namespace vipy::vietnamese::tone_tables
