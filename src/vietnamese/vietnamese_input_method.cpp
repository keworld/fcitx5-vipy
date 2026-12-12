#include "vietnamese_input_method.hpp"
#include "config_keys.hpp"
#include "key_tokens.hpp"
#include "unicode.hpp"
#include <algorithm>
#include <cctype>
#include <utility>

namespace vipy::vietnamese {

namespace {
    bool asciiAlnum(const std::string &s) {
        return s.size() == 1 &&
               std::isalnum(static_cast<unsigned char>(s[0]));
    }

    // Tìm chỉ số codepoint của base_ mà một phím Mark/Tone vừa sửa đổi, bằng
    // cách định vị byte cuối cùng khác nhau giữa word trước và sau action.
    // placeTone/placeMark thay thế một hoặc hai codepoint nguyên âm liền kề
    // tại chỗ nên số codepoint không đổi; tiền tố/đuôi chung nằm đúng ranh
    // giới codepoint, và việc đếm byte đầu UTF-8 cho ra chỉ số codepoint.
    int lastChangedCp(const std::string &oldWord, const std::string &newWord) {
        const size_t limit = std::min(oldWord.size(), newWord.size());
        size_t prefix = 0;
        while (prefix < limit && oldWord[prefix] == newWord[prefix])
            ++prefix;
        size_t suffix = 0;
        while (suffix < limit - prefix &&
               oldWord[oldWord.size() - 1 - suffix] ==
               newWord[newWord.size() - 1 - suffix])
            ++suffix;
        if (prefix + suffix >= oldWord.size())
            return -1;
        int count = 0;
        for (size_t i = 0; i + suffix < oldWord.size(); ++i) {
            const auto byte = static_cast<unsigned char>(oldWord[i]);
            if ((byte & 0xC0U) != 0x80U)
                ++count;
        }
        return count - 1;
    }
}

std::string VietnameseInputMethod::reconstructCached(const std::string &word) const {
    if (word == reconCacheKey_) {
        return reconCacheVal_;
    }
    reconCacheVal_ = phon_.reconstruction(word);
    reconCacheKey_ = word;
    return reconCacheVal_;
}


VietnameseInputMethod::VietnameseInputMethod(InputMethod method,
                                             std::string_view userConfigDir)
    : dict_(SyllableDict::sharedInstance(userConfigDir)) {
    setInputMethod(method);
    reset();
}

void VietnameseInputMethod::setInputMethod(InputMethod method) {
    method_ = method;
    rebuildSchema();
    reset();
}

void VietnameseInputMethod::rebuildSchema() {
    switch (method_) {
    case InputMethod::Vni:
        schema_ = std::make_unique<VNISchema>();
        break;
    case InputMethod::Custom:
        schema_ = std::make_unique<CustomSchema>(customKeymap_);
        break;
    case InputMethod::Telex:
    default:
        schema_ = std::make_unique<TelexSchema>(loneW_);
        break;
    }
}

void VietnameseInputMethod::setCustomKeymap(
    const std::vector<std::pair<std::string, std::string>> &keymap) {
    customKeymap_ = keymap;
    if (method_ == InputMethod::Custom) {
        rebuildSchema();
    }
}

void VietnameseInputMethod::reportDiagnostic(const std::string &message) const {
    if (diagnosticCallback_) {
        diagnosticCallback_(message);
    }
}

void VietnameseInputMethod::setDiagnosticCallback(DiagnosticCallback callback) {
    diagnosticCallback_ = std::move(callback);
}

void VietnameseInputMethod::loadMacrosChecked() {
    macroDiagnostic_ = {};
    if (macroFile_.empty() || !macroEnabled_) {
        return;
    }

    const auto loadResult = loadMacros(macroFile_, macros_);
    macroDiagnostic_.attempted = true;
    macroDiagnostic_.fileFound = loadResult.fileFound;
    macroDiagnostic_.loaded = loadResult.loaded;
    macroDiagnostic_.path = loadResult.resolvedPath;

    if (!loadResult.fileFound) {
        reportDiagnostic("[vipy] cannot load macros from " + loadResult.resolvedPath);
    }
}

void VietnameseInputMethod::setConfig(const std::string &key, bool value) {
    if (key == config_keys::enableLoneW) {
        loneW_ = value;
        if (auto *s = dynamic_cast<TelexSchema*>(schema_.get()))
            s->setLoneW(value);
    }
    else if (key == config_keys::enableSpellCheck)
        spellCheck_ = value;
    else if (key == config_keys::enableMacro)
        macroEnabled_ = value;
    else if (key == config_keys::enableAutoDecompose)
        autoDecompose_ = value;
    else if (key == config_keys::enableModernStyle) {
        modernStyle_ = value;
        phon_.setModernStyle(value);
    }
    else if (key == config_keys::enableFreeMarking) {
        freeMarking_ = value;
        phon_.setFreeMarking(value);
    }
    else if (key == config_keys::enableAutoNonVnRestore)
        autoNonVnRestore_ = value;
    else if (key == config_keys::enableCapitalizeMacro)
        capitalizeMacro_ = value;

    if (key == config_keys::enableMacro && value)
        loadMacrosChecked();

    reset();
}

void VietnameseInputMethod::setMacroFile(const std::string &file) {
    macroFile_ = file;
    if (macroEnabled_)
        loadMacrosChecked();
    reset();
}

void VietnameseInputMethod::reset() {
    base_.clear();
    literal_.clear();
    preedit_.clear();
    raw_.clear();
    appendPos_.clear();
    allMarks_.clear();
    lonePending_ = false;
}

void VietnameseInputMethod::restoreKeyStroke() {
    if (base_.empty() && literal_.empty()) {
        return;
    }
    base_.clear();
    literal_ = raw_;
    appendPos_.clear();
    allMarks_.clear();
    lonePending_ = false;
    sync();
}

void VietnameseInputMethod::sync() {
    preedit_ = base_ + literal_;
}

void VietnameseInputMethod::removeLastCpRaw() {
    if (allMarks_.empty()) {
        appendPos_.pop_back();
        raw_.pop_back();
        return;
    }
    const auto [appendPos, marksAtAppend] =
        appendPos_.back();
    appendPos_.pop_back();
    // Số mục allMarks_ tại thời điểm append chính là
    // ranh giới nhóm phím Mark/Tone gõ sau phím append đó.
    if (allMarks_.size() == marksAtAppend) {
        // Chưa có phím Mark/Tone nào sau appendPos nên
        // byte append đang nằm cuối raw_: xóa O(1).
        raw_.pop_back();
        return;
    }
    // Mọi phím Mark/Tone gõ sau phím append cuối cùng đều
    // sửa đổi cùng một codepoint: hoặc là codepoint vừa xóa
    // (từ kết thúc bằng nguyên âm) hoặc là codepoint trước
    // đó (phụ âm cuối có dấu thanh). Mục cuối cùng của
    // allMarks_ quyết định trường hợp nào.
    if (allMarks_.back().second ==
        static_cast<int>(appendPos_.size())) {
        // Cụm byte Mark/Tone liền kề sau appendPos đều
        // thuộc codepoint vừa xóa: xóa cụm đó cùng lúc.
        allMarks_.resize(marksAtAppend);
        raw_.erase(appendPos);
    } else {
        // Mark/Tone sau appendPos thuộc codepoint trước
        // đó: chỉ xóa byte append và lùi vị trí các phím
        // đó lại sau nó.
        for (size_t i = marksAtAppend;
             i < allMarks_.size(); ++i)
            --allMarks_[i].first;
        raw_.erase(appendPos, 1);
    }
}

VietnameseInputMethod::ProcessResult
VietnameseInputMethod::result(bool consumed, std::string commit) const {
    return {consumed, std::move(commit)};
}

VietnameseInputMethod::ProcessResult
VietnameseInputMethod::processKey(const std::string &key) {
    // Mọi tên phím đặc biệt ở dưới (điều hướng, Tab, Escape, Return,
    // Space, BackSpace) đều dài tối thiểu 2 byte. Phím 1 ký tự — tức mọi
    // chữ/số ASCII đi m qua đây — không thể khớp tên nào, nên bỏ qua trọn
    // khối so khớp thay vì trải 14 phép so sánh chuỗi trên mỗi phím.
    if (key.size() > 1) {
        // Phím điều hướng
        static const std::vector<std::string_view> nav = {
            key_tokens::Left, key_tokens::Up, key_tokens::Right, key_tokens::Down,
            key_tokens::Home, key_tokens::End, key_tokens::PageUp,
            key_tokens::PageDown, key_tokens::Delete
        };
        if (std::find(nav.begin(), nav.end(), std::string_view(key)) != nav.end() ||
            key == key_tokens::Tab) {
            if (preedit_.empty())
                return result();
            auto c = commitText();
            reset();
            return result(false, std::move(c));
        }

        // Phím Escape: hủy preedit
        if (key == key_tokens::Escape) {
            if (!preedit_.empty()) {
                reset();
                return result(true);
            }
            return result();
        }

        // Enter / Space: commit văn bản
        if (key == key_tokens::Return || key == key_tokens::Space) {
            if (preedit_.empty())
                return result();
            auto c = commitText();
            reset();
            return result(false, std::move(c));
        }

        // Backspace: xóa ký tự hiển thị cuối và đồng bộ raw_ theo
        // đúng các phím đã tạo ra ký tự đó, để spell-check và
        // auto-decompose vẫn có hiệu lực sau khi xóa.
        if (key == key_tokens::BackSpace) {
            if (preedit_.empty())
                return result();
            if (!literal_.empty()) {
                literal_.pop_back();
                raw_.pop_back();
                if (raw_.empty()) {
                    sync();
                    lonePending_ = false;
                } else {
                    const std::string replay = raw_;
                    reset();
                    for (char c : replay)
                        processKey(std::string(1, c));
                }
                return result(true);
            } else {
                auto u = unicode::fromUtf8(base_);
                if (!u.empty()) {
                    u.pop_back();
                    removeLastCpRaw();
                    base_ = unicode::toUtf8(u);
                    base_ = reconstructCached(base_);
                }
            }
            sync();
            lonePending_ = false;
            return result(true);
        }
    }

    // Ký tự không phải chữ/số ASCII: commit và chuyển tiếp
    if (!asciiAlnum(key)) {
        if (preedit_.empty())
            return result();
        auto c = commitText();
        reset();
        return result(false, std::move(c));
    }

    raw_ += key;
    const size_t rawPos = raw_.size() - 1;

    // Đang có phần literal: chỉ nối vào literal
    if (!literal_.empty()) {
        literal_ += key;
        sync();
        return result(true);
    }

    std::string word = base_;
    std::string literal;
    ActionType action = ActionType::None;

    // Xử lý "w" đứng một mình (ư)
    if (lonePending_ && (key == "w" || key == "W")) {
        removeLastCpRaw();
        auto u = unicode::fromUtf8(word);
        if (!u.empty())
            u.pop_back();
        word = unicode::toUtf8(u);
        literal = (key == "W") ? "W" : "w";
        action = ActionType::None;
    }
    else {
        auto a = schema_->match(word, key);
        action = a.type;
        switch (a.type) {
            case ActionType::None:
                if (phon_.canGrow(word + key)) {
                    word += key;
                    appendPos_.push_back(
                        {rawPos, allMarks_.size()});
                } else {
                    base_.clear();
                    literal_.assign(raw_);
                    appendPos_.clear();
                    allMarks_.clear();
                    lonePending_ = false;
                    sync();
                    return result(true);
                }
                break;
            case ActionType::Mark: {
                const std::string oldWord = word;
                word = phon_.placeMark(word, a.value);
                int cp = lastChangedCp(oldWord, word);
                if (cp < 0)
                    // Phím Mark không đổi word (dấu đã có sẵn):
                    // quy về codepoint của phím Mark trước đó.
                    cp = allMarks_.empty()
                        ? static_cast<int>(appendPos_.size()) - 1
                        : allMarks_.back().second;
                allMarks_.emplace_back(rawPos, cp);
                break;
            }
            case ActionType::Tone: {
                if (!freeMarking_ && !phon_.lastCharIsVowel(word)) {
                    // Bamboo without free tone marking only accepts a tone
                    // when the last appended key is a vowel; otherwise the
                    // key falls back to a literal character.
                    literal = key;
                    action = ActionType::None;
                    break;
                }
                const std::string oldWord = word;
                word = phon_.placeTone(word, a.value);
                int cp = lastChangedCp(oldWord, word);
                if (cp < 0)
                    cp = static_cast<int>(appendPos_.size()) - 1;
                allMarks_.emplace_back(rawPos, cp);
                break;
            }
            case ActionType::ToggleTone:
                word = phon_.stripTone(word);
                literal = key;
                break;
            case ActionType::ToggleMark:
                word = phon_.stripMark(word, a.value);
                literal = key;
                break;
            case ActionType::LoneW:
                word += (key == "W") ? "Ư" : "ư";
                appendPos_.push_back(
                    {rawPos, allMarks_.size()});
                break;
        }
    }

    base_ = reconstructCached(word);
    literal_ += literal;
    sync();
    lonePending_ = (action == ActionType::LoneW);
    return result(true);
}

std::string VietnameseInputMethod::commitText() const {
    std::string text = preedit_;
    const std::string &fallback = !raw_.empty() ? raw_ : text;
    bool invalid = false;

    // Kiểm tra toàn bộ preedit (base_ + literal_): một từ hợp lệ kèm
    // đuôi chữ cái chưa gõ xong vẫn là chuỗi sai và phải xả về raw.
    if (!base_.empty()) {
        invalid = spellCheck_
            ? !dict_.isValidWord(unicode::lower(preedit_))
            : !phon_.isValidShape(preedit_);
    }

    if (autoDecompose_ && invalid) {
        //Chỉ xả dấu nếu text thực sự có dấu/thanh điệu để xả.
        std::string bareText = phon_.bare(text);
        if (bareText != text && autoNonVnRestore_) {
            text = fallback;
        }
    } else if (spellCheck_ && invalid && autoNonVnRestore_) {
        text = fallback;
    }

    // Áp dụng macro
    text = applyMacro(text, macros_, macroEnabled_, capitalizeMacro_);

    if (text == preedit_ && raw_ != preedit_ && macroEnabled_) {
        auto m = applyMacro(raw_, macros_, true, capitalizeMacro_);
        if (m != raw_)
            text = m;
    }

    return text;
}

std::string VietnameseInputMethod::commitAndReset() {
    auto c = commitText();
    reset();
    return c;
}

} // namespace vipy::vietnamese
