#include "vipy_state.hpp"

#include <fcitx/event.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <fcitx/userinterfacemanager.h>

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
        if ((sym >= 'a' && sym <= 'z') || (sym >= 'A' && sym <= 'Z') ||
            (sym >= '0' && sym <= '9')) {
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
    int modifiers = 0;
    if (event.key().states().test(fcitx::KeyState::Shift)) modifiers |= 1;
    if (event.key().states().test(fcitx::KeyState::Ctrl)) modifiers |= 2;
    if (event.key().states().test(fcitx::KeyState::Alt)) modifiers |= 4;
    const auto result =
        engine_.processKey(keyToken(event.key().sym()), modifiers,
                           event.isRelease());
    if (!result.commit.empty() && ic_) ic_->commitString(result.commit);
    current_ = result.preedit;
    cursor_ = result.cursor;
    updatePreedit();
    if (result.consumed) event.filterAndAccept();
}

void VipyState::reset() {
    if (ic_ && !current_.empty()) {
        const std::string committed = engine_.deactivate();
        if (!committed.empty()) {
            ic_->commitString(committed);
        } else {
            ic_->commitString(current_);
        }
    } else {
        engine_.reset();
    }
    current_.clear();
    cursor_ = 0;
    updatePreedit();
}

void VipyState::commitAndReset(const std::string &suffix) {
    if (ic_ && !current_.empty()) {
        // Sử dụng engine_.deactive() để đảm bảo gọi đúng luồng chuẩn
        // mà core engine đã định nghĩa (commit rồi tự reset bên trong)
        const std::string commited = engine_.deactivate();
        if (!commited.empty()) {
            ic_->commitString(commited + suffix);
        } else {
            // Fallback an toàn nếu deactivate đã reset core trước
            ic_->commitString(current_ + suffix);
        }
    } else {
        engine_.reset();
    }
    current_.clear();
    cursor_ = 0;
    updatePreedit();
}

void VipyState::updatePreedit() {
    if (!ic_) {
        return;
    }
    auto &inputPanel = ic_->inputPanel();
    inputPanel.reset();
    if (current_.empty()) {
        ic_->updatePreedit();
        ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
        return;
    }
    const bool useClientPreedit =
        ic_->capabilityFlags().test(fcitx::CapabilityFlag::Preedit);
    fcitx::TextFormatFlags formatFlags{fcitx::TextFormatFlag::Underline};
    fcitx::Text text(current_, formatFlags);
    // fcitx::Text stores the cursor as a UTF-8 byte offset.
    text.setCursor(static_cast<int>(current_.size()));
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
