#pragma once

#include <string_view>

namespace vipy::vietnamese::config_keys {

inline constexpr std::string_view enableLoneW = "enable_lone_w";
inline constexpr std::string_view enableSpellCheck = "enable_spell_check";
inline constexpr std::string_view enableMacro = "enable_macro";
inline constexpr std::string_view enableAutoDecompose = "enable_auto_decompose";
inline constexpr std::string_view enableModernStyle = "enable_modern_style";
inline constexpr std::string_view enableFreeMarking = "enable_free_marking";
inline constexpr std::string_view enableAutoNonVnRestore =
    "enable_auto_non_vn_restore";
inline constexpr std::string_view outputCharset = "output_charset";
inline constexpr std::string_view enableDisplayUnderline =
    "enable_display_underline";
inline constexpr std::string_view enableCapitalizeMacro =
    "enable_capitalize_macro";

} // namespace vipy::vietnamese::config_keys
