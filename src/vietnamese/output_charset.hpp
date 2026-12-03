#pragma once

#include <array>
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

} // namespace vipy::vietnamese
