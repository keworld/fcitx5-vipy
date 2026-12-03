#include "macro.hpp"
#include "data_paths.hpp"
#include "unicode.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace vipy::vietnamese {

namespace {

std::vector<std::string> csv(const std::string &line) {
    std::vector<std::string> out;
    std::string field;
    bool quoted = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];

        if (c == '"') {
            if (quoted && i + 1 < line.size() && line[i + 1] == '"') {
                field += c;
                ++i;
            } else {
                quoted = !quoted;
            }
        } else if (c == ',' && !quoted) {
            out.push_back(field);
            field.clear();
        } else {
            field += c;
        }
    }

    out.push_back(field);
    return out;
}

std::string resolve(std::string path) {
    std::filesystem::path p(path);

    if (p.is_absolute() && std::filesystem::is_regular_file(p)) {
        return path;
    }

    std::vector<std::filesystem::path> c = {
        p,
        std::filesystem::path(VIPY_DATA_DIR) / p,
        std::filesystem::path(VIPY_SOURCE_DATA_DIR) / p,
        std::filesystem::path(VIPY_SOURCE_DICT_DIR) / p
    };

    if (const char *home = std::getenv("HOME")) {
        c.emplace_back(std::filesystem::path(home) / ".config" /
                       std::string(data_paths::appDataSubdir) / p.filename());
    }

    for (const auto &x : c) {
        if (std::filesystem::is_regular_file(x)) {
            return x.string();
        }
    }

    return path;
}

} // namespace anonymous

int loadMacros(const std::string &path, std::unordered_map<std::string, std::string> &macros) {
    std::ifstream f(resolve(path));
    if (!f) {
        return 0;
    }

    int loaded = 0;
    int lineNo = 0;
    std::string line;

    auto trim = [](std::string &s) {
        auto a = s.find_first_not_of(" \t\r\n");
        auto b = s.find_last_not_of(" \t\r\n");
        s = (a == std::string::npos) ? "" : s.substr(a, b - a + 1);
    };

    while (std::getline(f, line)) {
        ++lineNo;
        auto trimmed = line;
        auto first = trimmed.find_first_not_of(" \t");

        // Bỏ qua dòng trống hoặc comment
        if (first == std::string::npos || trimmed[first] == '#') {
            continue;
        }

        auto row = csv(line);
        std::string trigger;
        std::string replacement;

        // Phân tích cú pháp dựa trên định dạng dòng
        if (row.size() >= 2) {
            trigger = row[0];
            for (size_t i = 1; i < row.size(); ++i) {
                if (i > 1) {
                    replacement += ',';
                }
                replacement += row[i];
            }
        } else if (auto p = line.find('\t'); p != std::string::npos) {
            trigger = line.substr(0, p);
            replacement = line.substr(p + 1);
        } else if (auto p = line.find("=>"); p != std::string::npos) {
            trigger = line.substr(0, p);
            replacement = line.substr(p + 2);
        } else if (auto p = line.find('='); p != std::string::npos) {
            trigger = line.substr(0, p);
            replacement = line.substr(p + 1);
        } else {
            continue;
        }

        trim(trigger);
        trim(replacement);

        // Thêm vào map nếu hợp lệ
        if (!trigger.empty() && !macros.count(trigger)) {
            macros.emplace(trigger, replacement);
            ++loaded;
        }
    }

    return loaded;
}

namespace {

// bamboo's determineMacroCase: an all-lowercase trigger lowercases the
// replacement, an all-uppercase trigger uppercases it, anything mixed keeps
// the replacement exactly as configured.
std::string applyMacroCase(const std::string &trigger,
                           const std::string &replacement) {
    bool hasLower = false;
    bool hasUpper = false;
    for (char32_t cp : unicode::fromUtf8(trigger)) {
        if (u_islower(static_cast<UChar32>(cp))) {
            hasLower = true;
        } else if (u_isupper(static_cast<UChar32>(cp))) {
            hasUpper = true;
        }
    }
    if (!hasUpper) {
        return unicode::lower(replacement);
    }
    if (!hasLower) {
        return unicode::upper(replacement);
    }
    return replacement;
}

} // namespace

std::string applyMacro(const std::string &text, const std::unordered_map<std::string, std::string> &macros, bool enabled, bool capitalize) {
    if (!enabled || text.empty()) {
        return text;
    }

    auto i = macros.find(text);
    if (i != macros.end()) {
        return capitalize ? applyMacroCase(text, i->second) : i->second;
    }

    i = macros.find(unicode::lower(text));
    if (i != macros.end()) {
        return capitalize ? applyMacroCase(text, i->second) : i->second;
    }

    return text;
}

} // namespace vipy::vietnamese