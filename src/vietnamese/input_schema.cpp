#include "input_schema.hpp"
#include "unicode.hpp"

#include <algorithm>

namespace vipy::vietnamese {
namespace {

std::string lowerKey(const std::string &key) {
    std::string lowered = key;
    for (char &character : lowered) {
        const auto value = static_cast<unsigned char>(character);
        if (value >= 0x80) {
            return unicode::lower(key);
        }
        if (value >= 'A' && value <= 'Z') {
            character = static_cast<char>(value + ('a' - 'A'));
        }
    }
    return lowered;
}

// Chuỗi đã có đủ cả "ư" lẫn "ơ" liền kề, tức nguyên âm đôi "ươ": cả hai
// dấu râu (U+031B) đều đã được đặt.
bool hasDualHorn(const std::string &word) {
    const auto chars = unicode::fromUtf8(unicode::lower(word));
    for (size_t i = 0; i + 1 < chars.size(); ++i) {
        if (chars[i] == U'ư' && chars[i + 1] == U'ơ') {
            return true;
        }
    }
    return false;
}

} // namespace

Action InputSchema::match(const std::string &base, const std::string &key) const {
    if (base.empty()) {
        return {};
    }

    std::string k = lowerKey(key);

    // 1. Xử lý dấu thanh (Tone)
    if (auto it = tones_.find(k); it != tones_.end()) {
        int tone = it->second;
        int current = phon_.wordTone(base);

        if (tone == current) {
            return {tone, ActionType::ToggleTone};
        }

        if (phon_.hasVowel(base) && phon_.canGrow(base)) {
            const std::string finalConsonant =
                phon_.getFinalConsonant(base);
            if ((finalConsonant == "c" || finalConsonant == "p" ||
                 finalConsonant == "t" || finalConsonant == "ch") &&
                tone != 1 && tone != 5) {
                return {};
            }

            auto toned = phon_.placeTone(base, tone);
            if (toned != base) {
                return {tone, ActionType::Tone};
            }
        }

        return {};
    }

    // 2. Xử lý dấu mũ/râu (Mark)
    if (auto it = marks_.find(k); it != marks_.end()) {
        int mark = it->second;
        auto bare = phon_.stripTone(base);
        auto baseMarks = phon_.wordMark(bare);

        // 2.1 Kiểm tra các phụ âm d/D/đ/Đ ở rìa từ
        for (const auto &d : {std::string("d"), std::string("D")}) {
            auto lowerPair = unicode::lower(d) + k;

            std::string d_vi = (d == "d") ? "đ" : "Đ";

            bool starts_with_d = (bare.rfind(d, 0) == 0);
            bool ends_with_d = (bare.size() >= d.size() && bare.compare(bare.size() - d.size(), d.size(), d) == 0);

            bool starts_with_d_vi = (bare.rfind(d_vi, 0) == 0);
            bool ends_with_d_vi = (bare.size() >= d.size() && bare.compare(bare.size() - d.size(), d.size(), d_vi) == 0);

            bool edge = starts_with_d || ends_with_d || starts_with_d_vi || ends_with_d_vi;

            if (edge) {
                auto p = pairs_.find(lowerPair);

                if (p != pairs_.end()) {
                    bool mark_exists = (std::find(baseMarks.begin(), baseMarks.end(), p->second) != baseMarks.end());

                    if (mark_exists) {
                        return {p->second, ActionType::ToggleMark};
                    }

                    if (p->second == 4 && phon_.canPlaceMark(bare, 4)) {
                        return {4, ActionType::Mark};
                    }
                }
            }
        }

        // 2.2 Kiểm tra các thành phần nguyên âm
        auto comps = phon_.vowelComponents(bare);
        for (auto it_comp = comps.rbegin(); it_comp != comps.rend(); ++it_comp) {
            auto p = pairs_.find(*it_comp + k);

            if (p != pairs_.end()) {
                bool mark_exists = (std::find(baseMarks.begin(), baseMarks.end(), p->second) != baseMarks.end());

                if (mark_exists) {
                    if (p->second == 3 && hasDualHorn(bare)) {
                        // Chuỗi đã có đủ "ư" lẫn "ơ" liền kề ("ươ"): phím râu
                        // 'w'/'7' khớp chính là phím tạo 'ơ' của nguyên âm
                        // thứ hai, gõ lại chỉ là thừa. Tiêu thụ như Mark no-op
                        // (placeMark trả nguyên chuỗi), KHÔNG nhấc dấu.
                        return {p->second, ActionType::Mark};
                    }
                    return {p->second, ActionType::ToggleMark};
                }

                bool can_place_mark = (phon_.markPosition(bare, p->second) != -1) || phon_.canPlaceMark(bare, p->second);

                if (can_place_mark) {
                    return {p->second, ActionType::Mark};
                }
            }
        }
    }

    return {};
}

int InputSchema::isMark(const std::string &key) const {
    auto k = lowerKey(key);
    auto it = marks_.find(k);

    if (it == marks_.end()) {
        return -1;
    }

    return it->second;
}

int InputSchema::isTone(const std::string &key) const {
    auto k = lowerKey(key);
    auto it = tones_.find(k);

    if (it == tones_.end()) {
        return -1;
    }

    return it->second;
}

TelexSchema::TelexSchema(bool loneW) : loneW_(loneW) {
    tones_ = {
        {"s", 1}, {"f", 2}, {"r", 3}, {"x", 4}, {"j", 5}
    };

    marks_ = {
        {"w", 1}, {"a", 2}, {"e", 2}, {"o", 2}, {"d", 4}
    };

    pairs_ = {
        {"aa", 2}, {"aw", 1}, {"ee", 2}, {"oo", 2},
        {"ow", 3}, {"uw", 3}, {"dd", 4}
    };
}

Action TelexSchema::match(const std::string &base, const std::string &key) const {
    auto a = InputSchema::match(base, key);

    if (a.type != ActionType::None) {
        return a;
    }

    if (loneW_ && (key == "w" || key == "W")) {
        int val = (key == "W") ? 1 : -1;
        return {val, ActionType::LoneW};
    }

    return a;
}

VNISchema::VNISchema() {
    tones_ = {
        {"1", 1}, {"2", 2}, {"3", 3}, {"4", 4}, {"5", 5}
    };

    marks_ = {
        {"6", 2}, {"7", 3}, {"8", 1}, {"9", 4}
    };

    pairs_ = {
        {"a8", 1}, {"a6", 2}, {"e6", 2}, {"o6", 2},
        {"o7", 3}, {"u7", 3}, {"d9", 4}
    };
}

namespace {

std::string trim(const std::string &s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

int toneFromDefinition(const std::string &definition) {
    if (definition == "DauSac") return 1;
    if (definition == "DauHuyen") return 2;
    if (definition == "DauHoi") return 3;
    if (definition == "DauNga") return 4;
    if (definition == "DauNang") return 5;
    return -1;
}

// Maps a marked Vietnamese character to the Vipy mark code (1 breve,
// 2 hat, 3 horn, 4 dash). Tone-carrying variants are reduced to their base.
int markFromChar(char32_t c) {
    switch (c) {
    case U'ă': case U'Ă': return 1;
    case U'â': case U'Â':
    case U'ê': case U'Ê':
    case U'ô': case U'Ô': return 2;
    case U'ơ': case U'Ơ':
    case U'ư': case U'Ư': return 3;
    case U'đ': case U'Đ': return 4;
    default: return 0;
    }
}

} // namespace

CustomSchema::CustomSchema(
    const std::vector<std::pair<std::string, std::string>> &definitions) {
    for (const auto &[rawKey, rawDefinition] : definitions) {
        const auto keyChars = unicode::fromUtf8(lowerKey(trim(rawKey)));
        if (keyChars.empty()) {
            continue;
        }
        const std::string key = unicode::toUtf8({keyChars.front()});
        const std::string definition = trim(rawDefinition);

        if (const int tone = toneFromDefinition(definition); tone > 0) {
            tones_[key] = tone;
            continue;
        }

        // Mark definition: <effective-ons>_<results>[_<append>]. Only the
        // mark part is meaningful for Vipy; appending tails are ignored.
        const auto underscore = definition.find('_');
        if (underscore == std::string::npos || underscore == 0) {
            continue;
        }
        const std::string effectiveOn = definition.substr(0, underscore);
        std::string rest = definition.substr(underscore + 1);
        if (const auto second = rest.find('_'); second != std::string::npos) {
            rest = rest.substr(0, second);
        }

        const auto ons = unicode::fromUtf8(unicode::lower(effectiveOn));
        const auto results = unicode::fromUtf8(unicode::lower(rest));
        const size_t count = std::min(ons.size(), results.size());
        for (size_t i = 0; i < count; ++i) {
            const int mark = markFromChar(results[i]);
            if (mark > 0) {
                pairs_[unicode::toUtf8({ons[i]}) + key] = mark;
                // The base match() only looks at pairs_ when the key is
                // registered in marks_, so mirror the definition there.
                marks_[key] = mark;
            }
        }
    }
}

} // namespace vipy::vietnamese