#pragma once

#include <unicode/normalizer2.h>
#include <unicode/unistr.h>
#include <unicode/uchar.h>

#include <string>
#include <vector>

namespace vipy::unicode {

inline std::u32string fromUnicode(const icu::UnicodeString &text) {
    std::u32string result;
    for (int32_t i = 0; i < text.length();) {
        UChar32 cp = text.char32At(i);
        result.push_back(static_cast<char32_t>(cp));
        i += U16_LENGTH(cp);
    }
    return result;
}

inline icu::UnicodeString toUnicode(const std::u32string &value) {
    icu::UnicodeString text;
    for (char32_t cp : value) {
        text.append(static_cast<UChar32>(cp));
    }
    return text;
}

inline std::u32string fromUtf8(const std::string &value) {
    return fromUnicode(icu::UnicodeString::fromUTF8(value));
}

inline std::string toUtf8(const std::u32string &value) {
    icu::UnicodeString text = toUnicode(value);
    std::string result;
    text.toUTF8String(result);
    return result;
}

inline std::u32string normalize(const std::string &value, bool nfd) {
    UErrorCode status = U_ZERO_ERROR;
    const auto *normalizer = nfd ? icu::Normalizer2::getNFDInstance(status)
                                 : icu::Normalizer2::getNFCInstance(status);
    icu::UnicodeString input = icu::UnicodeString::fromUTF8(value);
    icu::UnicodeString output;
    normalizer->normalize(input, output, status);
    return fromUnicode(output);
}

inline std::u32string normalize(const std::u32string &value, bool nfd) {
    UErrorCode status = U_ZERO_ERROR;
    const auto *normalizer = nfd ? icu::Normalizer2::getNFDInstance(status)
                                 : icu::Normalizer2::getNFCInstance(status);
    icu::UnicodeString input = toUnicode(value);
    icu::UnicodeString output;
    normalizer->normalize(input, output, status);
    return fromUnicode(output);
}

inline std::string nfc(const std::string &value) {
    return toUtf8(normalize(value, false));
}

inline std::u32string nfd(const std::string &value) {
    return normalize(value, true);
}

inline std::u32string nfd(const std::u32string &value) {
    return normalize(value, true);
}

inline std::string lower(const std::string &value) {
    icu::UnicodeString text = icu::UnicodeString::fromUTF8(value);
    text.toLower();
    std::string result;
    text.toUTF8String(result);
    return result;
}

inline std::string upper(const std::string &value) {
    icu::UnicodeString text = icu::UnicodeString::fromUTF8(value);
    text.toUpper();
    std::string result;
    text.toUTF8String(result);
    return result;
}

inline bool isUpper(char32_t cp) {
    return u_isupper(static_cast<UChar32>(cp));
}

inline bool isCombining(char32_t cp) {
    return u_getCombiningClass(static_cast<UChar32>(cp)) != 0;
}

} // namespace vipy::unicode
