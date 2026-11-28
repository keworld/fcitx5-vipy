#pragma once

#include <string_view>

namespace vipy::vietnamese::config_keys {

inline constexpr std::string_view enableLoneW = "enable_lone_w";
inline constexpr std::string_view enableSpellCheck = "enable_spell_check";
inline constexpr std::string_view enableMacro = "enable_macro";
inline constexpr std::string_view enableAutoDecompose = "enable_auto_decompose";

} // namespace vipy::vietnamese::config_keys
