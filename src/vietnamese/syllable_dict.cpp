#include "syllable_dict.hpp"
#include "unicode.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <vector>

namespace vipy::vietnamese {

namespace {

std::string stripTone(const std::string &s) {
    static const std::unordered_map<char32_t, char32_t> map = {
        // A
        {U'á', U'a'}, {U'à', U'a'}, {U'ả', U'a'}, {U'ã', U'a'}, {U'ạ', U'a'},
        {U'ắ', U'ă'}, {U'ằ', U'ă'}, {U'ẳ', U'ă'}, {U'ẵ', U'ă'}, {U'ặ', U'ă'},
        {U'ấ', U'â'}, {U'ầ', U'â'}, {U'ẩ', U'â'}, {U'ẫ', U'â'}, {U'ậ', U'â'},
        // E
        {U'é', U'e'}, {U'è', U'e'}, {U'ẻ', U'e'}, {U'ẽ', U'e'}, {U'ẹ', U'e'},
        {U'ế', U'ê'}, {U'ề', U'ê'}, {U'ể', U'ê'}, {U'ễ', U'ê'}, {U'ệ', U'ê'},
        // I
        {U'í', U'i'}, {U'ì', U'i'}, {U'ỉ', U'i'}, {U'ĩ', U'i'}, {U'ị', U'i'},
        // O
        {U'ó', U'o'}, {U'ò', U'o'}, {U'ỏ', U'o'}, {U'õ', U'o'}, {U'ọ', U'o'},
        {U'ố', U'ô'}, {U'ồ', U'ô'}, {U'ổ', U'ô'}, {U'ỗ', U'ô'}, {U'ộ', U'ô'},
        {U'ớ', U'ơ'}, {U'ờ', U'ơ'}, {U'ở', U'ơ'}, {U'ỡ', U'ơ'}, {U'ợ', U'ơ'},
        // U
        {U'ú', U'u'}, {U'ù', U'u'}, {U'ủ', U'u'}, {U'ũ', U'u'}, {U'ụ', U'u'},
        {U'ứ', U'ư'}, {U'ừ', U'ư'}, {U'ử', U'ư'}, {U'ữ', U'ư'}, {U'ự', U'ư'},
        // Y
        {U'ý', U'y'}, {U'ỳ', U'y'}, {U'ỷ', U'y'}, {U'ỹ', U'y'}, {U'ỵ', U'y'}
    };

    auto x = unicode::fromUtf8(s);
    for (auto &c : x) {
        if (auto it = map.find(c); it != map.end()) {
            c = it->second;
        }
    }

    return unicode::toUtf8(x);
}

void addPrefixes(std::unordered_set<std::string> &set, const std::string &word) {
    auto add = [&](const std::string &s) {
        auto chars = unicode::fromUtf8(s);

        for (size_t i = 1; i <= chars.size(); ++i) {
            auto p = unicode::toUtf8(chars.substr(0, i));
            set.insert(p);

            auto a = p.find("ươ");
            if (a != std::string::npos) {
                set.insert(p.substr(0, a) + "uơ" + p.substr(a + 4));
            }

            auto b = p.find("ưo");
            if (b != std::string::npos) {
                set.insert(p.substr(0, b) + "uơ" + p.substr(b + 3));
            }
        }
    };

    add(word);
    add(stripTone(word));

    auto base = unicode::fromUtf8(word);
    for (auto &c : base) {
        switch (c) {
            case U'á': case U'à': case U'ả': case U'ã': case U'ạ':
            case U'ă': case U'â':
                c = U'a'; break;
            case U'é': case U'è': case U'ẻ': case U'ẽ': case U'ẹ':
            case U'ê':
                c = U'e'; break;
            case U'í': case U'ì': case U'ỉ': case U'ĩ': case U'ị':
                c = U'i'; break;
            case U'ó': case U'ò': case U'ỏ': case U'õ': case U'ọ':
            case U'ô': case U'ơ':
                c = U'o'; break;
            case U'ú': case U'ù': case U'ủ': case U'ũ': case U'ụ':
            case U'ư':
                c = U'u'; break;
            case U'ý': case U'ỳ': case U'ỷ': case U'ỹ': case U'ỵ':
                c = U'y'; break;
            case U'đ':
                c = U'd'; break;
            default:
                break;
        }
    }

    auto b = unicode::toUtf8(base);
    add(b);

    if (!base.empty() && base[0] == U'd') {
        base[0] = U'đ';
        add(unicode::toUtf8(base));
    }
}

} // namespace anonymous

SyllableDict &SyllableDict::instance() {
    static SyllableDict d;
    return d;
}

SyllableDict::SyllableDict() {
    load();
}

void SyllableDict::load() {
    std::vector<std::filesystem::path> candidates;
    const char *configured = std::getenv("FCITX_TELEX_DICT");

    if (configured) {
        candidates.emplace_back(configured);
        if (!std::filesystem::path(configured).is_absolute()) {
            candidates.emplace_back(std::filesystem::path(VIPY_DATA_DIR) / configured);
        }
    } else {
        const char *xdgConfigHome = std::getenv("XDG_CONFIG_HOME");
        const char *home = std::getenv("HOME");
        if (xdgConfigHome && *xdgConfigHome) {
            candidates.emplace_back(std::filesystem::path(xdgConfigHome) /
                                    "fcitx5-vipy/data/vietnamese.cm.dict");
        } else if (home && *home) {
            candidates.emplace_back(std::filesystem::path(home) /
                                    ".config/fcitx5-vipy/data/vietnamese.cm.dict");
        }

        const std::vector<std::filesystem::path> defaults = {
            std::filesystem::path(VIPY_DATA_DIR) / "vietnamese.cm.dict",
            std::filesystem::path("data") / "vietnamese.cm.dict",
            std::filesystem::path("data") / "dict" / "vietnamese.cm.dict",
            std::filesystem::path("dict") / "vietnamese.cm.dict"
        };
        candidates.insert(candidates.end(), defaults.begin(), defaults.end());
    }

    for (const auto &path : candidates) {
        std::ifstream f(path);
        if (!f) continue;

        std::string line;
        bool first = true;

        while (std::getline(f, line)) {
            if (first && line.find_first_not_of("0123456789") == std::string::npos) {
                first = false;
                continue;
            }
            first = false;

            auto slash = line.find('/');
            if (slash != std::string::npos) {
                line.resize(slash);
            }

            line = unicode::lower(line);
            if (!line.empty()) {
                words_.insert(line);
            }
        }
        break; // Chỉ đọc file từ candidate đầu tiên hợp lệ
    }

    for (const auto &w : words_) {
        toneStrippedWords_.insert(stripTone(w));
    }

    buildPrefixes();
}

void SyllableDict::buildPrefixes() {
    for (const auto &w : words_) {
        addPrefixes(prefixes_, w);
    }
}

bool SyllableDict::isValidPrefix(const std::string &s) const {
    return s.empty() || prefixes_.empty() || prefixes_.count(unicode::lower(s));
}

bool SyllableDict::isValidWord(const std::string &s) const {
    auto w = unicode::lower(s);
    if (w.empty() || words_.empty() || words_.count(w)) {
        return true;
    }

    auto x = unicode::fromUtf8(w);
    bool tone = false;
    std::string tone_chars = "áàảãạắằẳẵặấầẩẫậéèẻẽẹếềểễệíìỉĩịóòỏõọốồổỗộớờởỡợúùủũụứừửữựýỳỷỹỵ";

    for (auto c : x) {
        if (tone_chars.find(unicode::toUtf8({c})) != std::string::npos) {
            tone = true;
            break;
        }
    }

    if (tone) {
        return false;
    }

    return toneStrippedWords_.count(stripTone(w));
}

} // namespace vipy::vietnamese