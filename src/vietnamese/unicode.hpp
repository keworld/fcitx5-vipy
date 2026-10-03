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

namespace detail {

// Bản ICU gốc, giữ lại làm đường lùi cho các code point mà encoder nhanh
// không dám tự xử lý (surrogate lẻ, giá trị ngoài Unicode).
inline std::string toUtf8ViaIcu(const std::u32string &value) {
    icu::UnicodeString text = toUnicode(value);
    std::string result;
    text.toUTF8String(result);
    return result;
}

} // namespace detail

// Encoder UTF-8 trực tiếp, thay cho vòng append vào UnicodeString rồi
// toUTF8String của ICU. Chuỗi byte sinh ra giống hệt ICU; surrogate lẻ và
// code point ngoài lề Unicode vẫn đi qua ICU nên không đổi hành vi thay thế
// U+FFFD.
inline std::string toUtf8(const std::u32string &value) {
    std::string result;
    result.reserve(value.size() + value.size() / 2);
    for (char32_t cp : value) {
        const auto c = static_cast<uint32_t>(cp);
        if (c < 0x80) {
            result.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            result.push_back(static_cast<char>(0xC0 | (c >> 6)));
            result.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else if (c < 0x10000) {
            if (c >= 0xD800 && c <= 0xDFFF) {
                return detail::toUtf8ViaIcu(value);
            }
            result.push_back(static_cast<char>(0xE0 | (c >> 12)));
            result.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else if (c <= 0x10FFFF) {
            result.push_back(static_cast<char>(0xF0 | (c >> 18)));
            result.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            return detail::toUtf8ViaIcu(value);
        }
    }
    return result;
}

// Mọi code point ASCII đều ccc=0 và không có canonical decomposition, nên
// NFC/NFD của một chuỗi thuần ASCII chính là chuỗi đó; tương tự ICU chỉ map
// A-Z <-> a-z cho ASCII. Các fast path dưới đây dựa trên đúng hai điều kiện
// đó, còn chuỗi có byte >= 0x80 vẫn đi qua ICU như trước.
inline bool isAsciiOnly(const std::string &value) {
    for (char c : value) {
        if (static_cast<unsigned char>(c) >= 0x80) {
            return false;
        }
    }
    return true;
}

inline std::u32string normalize(const std::string &value, bool nfd) {
    if (isAsciiOnly(value)) {
        std::u32string result;
        result.reserve(value.size());
        for (char c : value) {
            result.push_back(static_cast<char32_t>(static_cast<unsigned char>(c)));
        }
        return result;
    }
    UErrorCode status = U_ZERO_ERROR;
    const auto *normalizer = nfd ? icu::Normalizer2::getNFDInstance(status)
                                 : icu::Normalizer2::getNFCInstance(status);
    icu::UnicodeString input = icu::UnicodeString::fromUTF8(value);
    icu::UnicodeString output;
    normalizer->normalize(input, output, status);
    return fromUnicode(output);
}

inline std::u32string normalize(const std::u32string &value, bool nfd) {
    bool ascii = true;
    for (char32_t cp : value) {
        if (cp >= 0x80) {
            ascii = false;
            break;
        }
    }
    if (ascii) {
        return value;
    }
    UErrorCode status = U_ZERO_ERROR;
    const auto *normalizer = nfd ? icu::Normalizer2::getNFDInstance(status)
                                 : icu::Normalizer2::getNFCInstance(status);
    icu::UnicodeString input = toUnicode(value);
    icu::UnicodeString output;
    normalizer->normalize(input, output, status);
    return fromUnicode(output);
}

inline std::string nfc(const std::string &value) {
    if (isAsciiOnly(value)) {
        return value;
    }
    return toUtf8(normalize(value, false));
}

inline std::u32string nfd(const std::string &value) {
    return normalize(value, true);
}

inline std::u32string nfd(const std::u32string &value) {
    return normalize(value, true);
}

inline std::string lower(const std::string &value) {
    if (isAsciiOnly(value)) {
        std::string result = value;
        for (char &c : result) {
            if (c >= 'A' && c <= 'Z') {
                c = static_cast<char>(c - 'A' + 'a');
            }
        }
        return result;
    }
    icu::UnicodeString text = icu::UnicodeString::fromUTF8(value);
    text.toLower();
    std::string result;
    text.toUTF8String(result);
    return result;
}

inline std::string upper(const std::string &value) {
    if (isAsciiOnly(value)) {
        std::string result = value;
        for (char &c : result) {
            if (c >= 'a' && c <= 'z') {
                c = static_cast<char>(c - 'a' + 'A');
            }
        }
        return result;
    }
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
