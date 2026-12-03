#pragma once

#include <array>
#include <string>
#include <string_view>

namespace vipy::vietnamese {

// Fixed, ordered subset of the bamboo-core charset list. The strings are the
// persisted config values (OutputCharset); the conversion table lives in
// output_charset.cpp. Keep this list as the single source of truth.
inline constexpr std::array<std::string_view, 7> charsetNames = {
    "Unicode",
    "TCVN3 (ABC)",
    "VNI Windows",
    "VIQR",
    "BKHCM 2",
    "Unicode C string Hex",
    "NCR Decimal",
};

enum class Charset {
    Unicode,
    Tcvn3Abc,
    VniWindows,
    Viqr,
    Bkhcm2,
    UnicodeCStringHex,
    NcrDecimal,
};

// Unknown names fall back to Unicode so a stale config can never lose text.
Charset charsetFromName(std::string_view name);
std::string_view charsetName(Charset charset);

// Converts Vietnamese UTF-8 text to the requested charset. Unicode is an
// identity copy; every other charset maps the characters found in the
// bamboo-core table and leaves all remaining characters untouched.
std::string convert(std::string_view utf8, Charset charset);
std::string convert(std::string_view utf8, std::string_view charsetName);

} // namespace vipy::vietnamese
