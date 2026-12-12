#pragma once

#include "input_schema.hpp"
#include "macro.hpp"
#include "syllable_dict.hpp"
#include "../input_method.hpp"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vipy::vietnamese {
class VietnameseInputMethod {
public:
    struct ProcessResult { bool consumed=false; std::string commit; };
    struct MacroLoadDiagnostic {
        bool attempted = false;
        bool fileFound = false;
        int loaded = 0;
        std::string path;
    };
    using DiagnosticCallback = std::function<void(const std::string &)>;

    explicit VietnameseInputMethod(InputMethod method = InputMethod::Telex,
                                   std::string_view userConfigDir = {});
    void setInputMethod(InputMethod);
    void setConfig(const std::string &, bool);
    void setCustomKeymap(
        const std::vector<std::pair<std::string, std::string>> &);
    void setMacroFile(const std::string &);
    void setDiagnosticCallback(DiagnosticCallback callback);
    ProcessResult processKey(const std::string &);
    std::string commitText() const;
    // Restores the current word to the literal keystrokes that produced it,
    // mirroring bamboo's "restore key stroke" action.
    void restoreKeyStroke();
    void reset();
    std::string commitAndReset();
    const std::string &preedit() const { return preedit_; }
    const MacroLoadDiagnostic &macroLoadDiagnostic() const {
        return macroDiagnostic_;
    }
private:
    void loadMacrosChecked();
    void reportDiagnostic(const std::string &message) const;
    void sync();
    void rebuildSchema();
    ProcessResult result(bool consumed=false, std::string commit={}) const;
    // Xóa codepoint cuối cùng của base_ khỏi raw_ theo đúng
    // các phím đã tạo ra nó (định nghĩa trong .cpp).
    void removeLastCpRaw();
    std::unique_ptr<InputSchema> schema_;
    InputMethod method_ = InputMethod::Telex;
    std::vector<std::pair<std::string, std::string>> customKeymap_;
    VietnamesePhonology phon_;
    SyllableDict &dict_;
    std::unordered_map<std::string,std::string> macros_;
    std::string macroFile_;
    MacroLoadDiagnostic macroDiagnostic_;
    DiagnosticCallback diagnosticCallback_;
    bool loneW_=true, spellCheck_=true, macroEnabled_=true, autoDecompose_=true;
    bool modernStyle_=false, freeMarking_=true, autoNonVnRestore_=true;
    bool capitalizeMacro_=true;
    std::string base_,literal_,preedit_,raw_;
    bool lonePending_=false;
    // raw_ luôn đồng bộ với preedit để BackSpace chỉ xóa đúng các phím
    // đã tạo ký tự hiển thị bị xóa, và spell-check/auto-decompose vẫn
    // có hiệu lực sau BackSpace. appendPos_[i] = {vị trí byte trong raw_
    // của phím append tạo codepoint thứ i của base_; số mục allMarks_
    // tại thời điểm append đó}. allMarks_ ghi nhận (vị trí byte,
    // codepoint) của mọi phím Mark/Tone. Mọi phím Mark/Tone gõ sau một
    // phím append đều sửa đổi cùng một codepoint, nên số mục allMarks_
    // tại thời điểm append chính là ranh giới của nhóm phím đó —
    // BackSpace xóa hoặc dịch nhóm này trong O(1) (trừ khi phải dịch
    // vị trí từng mục). Đường literal không cần ghi nhận gì nên không
    // thêm chi phí cho phím thường.
    std::vector<std::pair<size_t,size_t>> appendPos_;
    std::vector<std::pair<size_t,int>> allMarks_;
    // Cache memoization cho reconstruction — tránh gọi lặp lại trên cùng từ
    mutable std::string reconCacheKey_;
    mutable std::string reconCacheVal_;
    std::string reconstructCached(const std::string &word) const;
};
} // namespace vipy::vietnamese
