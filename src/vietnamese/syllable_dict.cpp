#include "syllable_dict.hpp"
#include "data_paths.hpp"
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

} // namespace anonymous

SyllableDict &SyllableDict::instance(std::string_view userConfigDir) {
    static SyllableDict d(userConfigDir);
    return d;
}

SyllableDict::SyllableDict(std::string_view userConfigDir) {
    load(userConfigDir);
}

namespace {

// Separate resolver: dictionary lookup keeps its own priority chain
// (FCITX_TELEX_DICT > user config > system/build) and is not shared with the
// macro resolver.
std::vector<std::filesystem::path> dictCandidates(std::string_view userConfigDir) {
    std::vector<std::filesystem::path> candidates;
    const char *configured = std::getenv("FCITX_TELEX_DICT");

    if (configured) {
        candidates.emplace_back(configured);
        if (!std::filesystem::path(configured).is_absolute()) {
            candidates.emplace_back(std::filesystem::path(VIPY_DATA_DIR) / configured);
        }
        return candidates;
    }

    std::filesystem::path config;
    if (!userConfigDir.empty()) {
        config = std::filesystem::path(userConfigDir);
    } else if (const char *xdgConfigHome = std::getenv("XDG_CONFIG_HOME");
               xdgConfigHome && *xdgConfigHome) {
        config = xdgConfigHome;
    } else if (const char *home = std::getenv("HOME"); home && *home) {
        config = std::filesystem::path(home) / ".config";
    }
    if (!config.empty()) {
        candidates.emplace_back(config /
                                std::string(data_paths::appDataSubdir) /
                                std::string(data_paths::dictFileName));
    }

    const std::vector<std::filesystem::path> defaults = {
        std::filesystem::path(VIPY_DATA_DIR) / std::string(data_paths::dictFileName),
        std::filesystem::path(VIPY_SOURCE_DATA_DIR) / std::string(data_paths::dictFileName),
        std::filesystem::path(VIPY_SOURCE_DICT_DIR) / std::string(data_paths::dictFileName)
    };
    candidates.insert(candidates.end(), defaults.begin(), defaults.end());
    return candidates;
}

} // namespace

void SyllableDict::load(std::string_view userConfigDir) {
    for (const auto &path : dictCandidates(userConfigDir)) {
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