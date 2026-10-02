#pragma once

#include "input_schema.hpp"
#include "macro.hpp"
#include "syllable_dict.hpp"
#include "../input_method.hpp"

#include <memory>
#include <string>
#include <unordered_map>

namespace vipy::vietnamese {
class VietnameseInputMethod {
public:
    struct ProcessResult { bool consumed=false; std::string commit,preedit; int cursor=0; };
    explicit VietnameseInputMethod(InputMethod method = InputMethod::Telex);
    void setInputMethod(InputMethod);
    void setConfig(const std::string &, bool);
    void setMacroFile(const std::string &);
    ProcessResult processKey(const std::string &, int modifiers=0, bool release=false);
    std::string commitText() const;
    void reset();
    std::string commitAndReset();
    const std::string &preedit() const { return preedit_; }
private:
    void sync();
    ProcessResult result(bool consumed=false, const std::string &commit={}) const;
    std::unique_ptr<InputSchema> schema_;
    InputMethod method_;
    VietnamesePhonology phon_;
    SyllableDict &dict_;
    std::unordered_map<std::string,std::string> macros_;
    std::string macroFile_;
    bool loneW_=true, spellCheck_=true, macroEnabled_=true, autoDecompose_=true;
    std::string base_,literal_,preedit_,raw_;
    bool lonePending_=false, rawFallbackValid_=true;
    // Cache memoization cho reconstruction — tránh gọi lặp lại trên cùng từ
    mutable std::string reconCacheKey_;
    mutable std::string reconCacheVal_;
    std::string reconstructCached(const std::string &word) const;
};
} // namespace vipy::vietnamese
