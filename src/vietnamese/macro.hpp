#pragma once

#include <string>
#include <unordered_map>

namespace vipy::vietnamese {
int loadMacros(const std::string &, std::unordered_map<std::string,std::string> &);
std::string applyMacro(const std::string &, const std::unordered_map<std::string,std::string> &, bool enabled=true, bool capitalize=true);
} // namespace vipy::vietnamese
