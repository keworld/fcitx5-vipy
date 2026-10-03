#include "vietnamese_input_method.hpp"
#include "unicode.hpp"
#include <algorithm>
#include <cctype>
#include <utility>

namespace vipy::vietnamese {

namespace {
    constexpr int hotkey = 6;

    bool asciiAlnum(const std::string &s) {
        return s.size() == 1 &&
               std::isalnum(static_cast<unsigned char>(s[0]));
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


VietnameseInputMethod::VietnameseInputMethod(InputMethod method)
    : method_(method),
      dict_(SyllableDict::instance()) {
    setInputMethod(method);
    reset();
}

void VietnameseInputMethod::setInputMethod(InputMethod method) {
    method_ = method;
    if (method == InputMethod::Vni)
        schema_ = std::make_unique<VNISchema>();
    else
        schema_ = std::make_unique<TelexSchema>(loneW_);
    reset();
}

void VietnameseInputMethod::setConfig(const std::string &key, bool value) {
    if (key == "enable_lone_w") {
        loneW_ = value;
        if (auto *s = dynamic_cast<TelexSchema*>(schema_.get()))
            s->setLoneW(value);
    }
    else if (key == "enable_spell_check")
        spellCheck_ = value;
    else if (key == "enable_macro")
        macroEnabled_ = value;
    else if (key == "enable_auto_decompose")
        autoDecompose_ = value;

    if (key == "enable_macro" && value && !macroFile_.empty())
        loadMacros(macroFile_, macros_);

    reset();
}

void VietnameseInputMethod::setMacroFile(const std::string &file) {
    macroFile_ = file;
    if (macroEnabled_)
        loadMacros(file, macros_);
    reset();
}

void VietnameseInputMethod::reset() {
    base_.clear();
    literal_.clear();
    preedit_.clear();
    raw_.clear();
    lonePending_ = false;
    rawFallbackValid_ = true;
}

void VietnameseInputMethod::sync() {
    preedit_ = base_ + literal_;
}

VietnameseInputMethod::ProcessResult
VietnameseInputMethod::result(bool consumed, std::string commit) const {
    return {consumed, std::move(commit)};
}

VietnameseInputMethod::ProcessResult
VietnameseInputMethod::processKey(const std::string &key, int mods, bool release) {
    // Bỏ qua sự kiện nhả phím
    if (release)
        return result();

    // Phím hotkey (Ctrl/Alt...)
    if (mods & hotkey) {
        if (preedit_.empty())
            return result();
        auto c = commitText();
        reset();
        return result(false, std::move(c));
    }

    // Mọi tên phím đặc biệt ở dưới (điều hướng, Tab, Escape, Return,
    // Space, BackSpace) đều dài tối thiểu 2 byte. Phím 1 ký tự — tức mọi
    // chữ/số ASCII đi m qua đây — không thể khớp tên nào, nên bỏ qua trọn
    // khối so khớp thay vì trải 14 phép so sánh chuỗi trên mỗi phím.
    if (key.size() > 1) {
        // Phím điều hướng
        static const std::vector<std::string> nav = {
            "Left", "Up", "Right", "Down",
            "Home", "End", "PageUp", "PageDown", "Delete"
        };
        if (std::find(nav.begin(), nav.end(), key) != nav.end() || key == "Tab") {
            if (preedit_.empty())
                return result();
            auto c = commitText();
            reset();
            return result(false, std::move(c));
        }

        // Phím Escape: hủy preedit
        if (key == "Escape") {
            if (!preedit_.empty()) {
                reset();
                return result(true);
            }
            return result();
        }

        // Enter / Space: commit văn bản
        if (key == "Return" || key == "Space") {
            if (preedit_.empty())
                return result();
            auto c = commitText();
            reset();
            return result(false, std::move(c));
        }

        // Backspace: xóa ký tự
        if (key == "BackSpace") {
            if (preedit_.empty())
                return result();
            if (!raw_.empty())
                raw_.pop_back();
            if (!literal_.empty())
                literal_.pop_back();
            else {
                auto u = unicode::fromUtf8(base_);
                if (!u.empty())
                    u.pop_back();
                base_ = unicode::toUtf8(u);
                base_ = reconstructCached(base_);
            }
            sync();
            lonePending_ = false;
            rawFallbackValid_ = false;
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
                if (phon_.canGrow(word + key))
                    word += key;
                else
                    literal = key;
                break;
            case ActionType::Mark:
                word = phon_.placeMark(word, a.value);
                break;
            case ActionType::Tone:
                word = phon_.placeTone(word, a.value);
                break;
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
    const std::string &fallback =
        rawFallbackValid_ && !raw_.empty() ? raw_ : text;
    bool invalid = false;

    if (!base_.empty()) {
        invalid = spellCheck_
            ? !dict_.isValidWord(unicode::lower(base_))
            : !phon_.isValidShape(preedit_);
    }

    if (autoDecompose_ && invalid) {
        //Chỉ xả dấu nếu text thực sự có dấu/thanh điệu để xả.
        std::string bareText = phon_.bare(text);
        text = (bareText == text) ? text : fallback;
    } else if (spellCheck_ && invalid)
        text = fallback;

    // Áp dụng macro
    text = applyMacro(text, macros_, macroEnabled_);

    if (text == preedit_ && rawFallbackValid_ && raw_ != preedit_ &&
        macroEnabled_) {
        auto m = applyMacro(raw_, macros_, true);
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
