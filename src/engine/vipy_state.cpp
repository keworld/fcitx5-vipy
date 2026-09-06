#include "vipy_state.hpp"

#include <fcitx/event.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>

#include <cstdlib>
#include <filesystem>

namespace vipy::fcitx_wrapper {
namespace {

std::string keyToken(fcitx::KeySym sym) {
    switch (sym) {
    case FcitxKey_BackSpace: return "BackSpace";
    case FcitxKey_Return: return "Return";
    case FcitxKey_Escape: return "Escape";
    case FcitxKey_Tab: return "Tab";
    case FcitxKey_space: return "Space";
    case FcitxKey_Left: return "Left";
    case FcitxKey_Up: return "Up";
    case FcitxKey_Right: return "Right";
    case FcitxKey_Down: return "Down";
    case FcitxKey_Home: return "Home";
    case FcitxKey_End: return "End";
    case FcitxKey_Prior: return "PageUp";
    case FcitxKey_Next: return "PageDown";
    case FcitxKey_Delete: return "Delete";
    default:
        if (sym >= 32 && sym <= 126) {
            return std::string(1, static_cast<char>(sym));
        }
        return {};
    }
}

} // namespace

std::string macroFilePath() {
    const char *xdg = std::getenv("XDG_CONFIG_HOME");
    const char *home = std::getenv("HOME");
    std::filesystem::path config =
        (xdg && *xdg) ? std::filesystem::path(xdg)
                      : (home && *home ? std::filesystem::path(home) / ".config"
                                       : std::filesystem::path{});
    auto user = config / "fcitx5-vipy" / "data" / "vietnamese.macro";
    return std::filesystem::is_regular_file(user)
               ? user.string()
               : std::string(VIPY_DATA_DIR) + "/vietnamese.macro";
}

VipyState::VipyState(VipyConfig *config, fcitx::InputContext *ic)
    : engine_(*config->inputMethod), config_(*config), ic_(ic) {
    syncConfig();
}

void VipyState::syncConfig() {
    engine_.setInputMethod(*config_.inputMethod);
    engine_.setConfig("enable_lone_w", *config_.enableLoneW);
    engine_.setConfig("enable_spell_check", *config_.enableSpellCheck);
    engine_.setConfig("enable_macro", *config_.enableMacro);
    engine_.setConfig("enable_auto_decompose", *config_.enableAutoDecompose);
    engine_.setMacroFile(macroFilePath());
}

void VipyState::keyEvent(fcitx::KeyEvent &event) {
    if (event.isRelease() || event.key().isModifier()) {
        return;
    }

    auto states = event.key().states();

    // 1. Nhường đường cho phím tắt hệ thống (Ctrl / Alt / Super)
    bool hasHotKeyModifier = states.test(fcitx::KeyState::Ctrl) ||
                             states.test(fcitx::KeyState::Alt) ||
                             states.test(fcitx::KeyState::Super);

    if (hasHotKeyModifier) {
        if (!engine_.preedit().empty()) {
            commitAndReset();
        }
        return;
    }

    // 2. Chuyển đổi KeySym thành chuỗi ký tự chuẩn
    std::string key_str = keyToken(event.key().sym());
    if (key_str.empty()) {
        return;
    }

    // 3. Xử lý qua engine tiếng Việt (truyền modifiers = 0 để loại bỏ nhiễu NumLock/CapsLock)
    auto result = engine_.processKey(key_str, 0, false);

    // 4. Nếu engine không tiêu thụ phím (ví dụ: Backspace khi preedit rỗng)
    if (!result.consumed) {
        if (!engine_.preedit().empty()) {
            commitAndReset();
        }
        return;
    }

    // 5. Engine tiêu thụ phím thành công -> Chặn sự kiện khỏi OS
    event.filterAndAccept();

    if (!result.commit.empty()) {
        ic_->commitString(result.commit);
    }

    updatePreedit();
}

void VipyState::reset() {
    engine_.reset();
    updatePreedit();
}

void VipyState::commitAndReset(const std::string &suffix) {
    std::string text = engine_.commitAndReset() + suffix;

    if (!text.empty()) {
        ic_->commitString(text);
    }
    updatePreedit();
}

void VipyState::updatePreedit() {
    if (!ic_) {
        return;
    }
    auto &inputPanel = ic_->inputPanel();
    inputPanel.reset();

    const std::string &preeditStr = engine_.preedit();

    if (preeditStr.empty()) {
        ic_->updatePreedit();
        ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
        return;
    }

    const bool useClientPreedit =
        ic_->capabilityFlags().test(fcitx::CapabilityFlag::Preedit);
    fcitx::TextFormatFlags formatFlags{fcitx::TextFormatFlag::Underline};
    fcitx::Text text(preeditStr, formatFlags);

    text.setCursor(static_cast<int>(preeditStr.size()));

    if (useClientPreedit) {
        inputPanel.setPreedit(fcitx::Text{});
        inputPanel.setClientPreedit(text);
    } else {
        inputPanel.setClientPreedit(fcitx::Text{});
        inputPanel.setPreedit(text);
    }

    ic_->updatePreedit();
    ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
}

} // namespace vipy::fcitx_wrapper