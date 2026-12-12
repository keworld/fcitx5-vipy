#pragma once

#include <string>
#include <unordered_map>

namespace vipy::vietnamese {

struct MacroLoadResult {
    int loaded = 0;
    bool fileFound = false;
    std::string resolvedPath;
};

MacroLoadResult loadMacros(const std::string &path,
                           std::unordered_map<std::string, std::string> &macros);
std::string applyMacro(const std::string &text,
                       const std::unordered_map<std::string, std::string> &macros,
                       bool enabled = true, bool capitalize = true);
} // namespace vipy::vietnamese
