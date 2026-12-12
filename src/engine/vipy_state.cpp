#include "vipy_state.hpp"
#include "../vietnamese/config_keys.hpp"
#include "../vietnamese/data_paths.hpp"
#include "../vietnamese/key_tokens.hpp"

#include <fcitx/event.h>
#include <fcitx-utils/standardpaths.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputpanel.h>
#include <fcitx-utils/log.h>

#include <cstdlib>
#include <filesystem>
#include <mutex>

namespace vipy::fcitx_wrapper {
namespace {

std::string keyToken(fcitx::KeySym sym) {
    namespace key_tokens = vietnamese::key_tokens;
    switch (sym) {
    case FcitxKey_BackSpace: return std::string(key_tokens::BackSpace);
    case FcitxKey_Return: return std::string(key_tokens::Return);
    case FcitxKey_Escape: return std::string(key_tokens::Escape);
    case FcitxKey_Tab: return std::string(key_tokens::Tab);
    case FcitxKey_space: return std::string(key_tokens::Space);
    case FcitxKey_Left: return std::string(key_tokens::Left);
    case FcitxKey_Up: return std::string(key_tokens::Up);
    case FcitxKey_Right: return std::string(key_tokens::Right);
    case FcitxKey_Down: return std::string(key_tokens::Down);
    case FcitxKey_Home: return std::string(key_tokens::Home);
    case FcitxKey_End: return std::string(key_tokens::End);
    case FcitxKey_Prior: return std::string(key_tokens::PageUp);
    case FcitxKey_Next: return std::string(key_tokens::PageDown);
    case FcitxKey_Delete: return std::string(key_tokens::Delete);

    // ===== KeyPad (bàn phím số bên phải) =====
    case FcitxKey_KP_0: return "0";
    case FcitxKey_KP_1: return "1";
    case FcitxKey_KP_2: return "2";
    case FcitxKey_KP_3: return "3";
    case FcitxKey_KP_4: return "4";
    case FcitxKey_KP_5: return "5";
    case FcitxKey_KP_6: return "6";
    case FcitxKey_KP_7: return "7";
    case FcitxKey_KP_8: return "8";
    case FcitxKey_KP_9: return "9";
    case FcitxKey_KP_Decimal: return ".";   // dấu chấm (khi NumLock bật)
    case FcitxKey_KP_Separator: return "."; // phím phân cách thập phân (một số layout)
    case FcitxKey_KP_Add: return "+";
    case FcitxKey_KP_Subtract: return "-";
    case FcitxKey_KP_Multiply: return "*";
    case FcitxKey_KP_Divide: return "/";
    case FcitxKey_KP_Enter: return std::string(key_tokens::Return); // Enter trên KeyPad
    case FcitxKey_KP_Equal: return "=";

    // KeyPad khi NumLock TẮT (các phím điều hướng)
    case FcitxKey_KP_Home: return std::string(key_tokens::Home);
    case FcitxKey_KP_End: return std::string(key_tokens::End);
    case FcitxKey_KP_Prior: return std::string(key_tokens::PageUp);
    case FcitxKey_KP_Next: return std::string(key_tokens::PageDown);
    case FcitxKey_KP_Left: return std::string(key_tokens::Left);
    case FcitxKey_KP_Up: return std::string(key_tokens::Up);
    case FcitxKey_KP_Right: return std::string(key_tokens::Right);
    case FcitxKey_KP_Down: return std::string(key_tokens::Down);
    case FcitxKey_KP_Insert: return std::string(key_tokens::Insert);
    case FcitxKey_KP_Delete: return std::string(key_tokens::Delete);
    case FcitxKey_KP_Begin: return std::string(key_tokens::Home);

    default:
        if (sym >= 32 && sym <= 126) {
            return std::string(1, static_cast<char>(sym));
        }
        return {};
    }
}

} // namespace

std::string userConfigDir() {
    return fcitx::StandardPaths::global()
        .userDirectory(fcitx::StandardPathsType::Config)
        .string();
}

std::string macroFilePath(const std::string &configDir) {
    auto user = std::filesystem::path(configDir) /
                std::string(vietnamese::data_paths::appDataSubdir) /
                std::string(vietnamese::data_paths::macroFileName);
    return std::filesystem::is_regular_file(user)
               ? user.string()
               : std::string(VIPY_DATA_DIR) + "/" +
                     std::string(vietnamese::data_paths::macroFileName);
}

VipyState::VipyState(VipyConfig *config, const VipyCustomKeymap *customKeymap,
                     fcitx::InputContext *ic)
    : engine_(*config->inputMethod, userConfigDir()), config_(*config),
      customKeymap_(customKeymap), ic_(ic) {
    engine_.setDiagnosticCallback([](const std::string &message) {
        FCITX_WARN() << message;
    });

    static std::once_flag dictionaryWarning;
    std::call_once(dictionaryWarning, [] {
        const auto &dict = vietnamese::SyllableDict::sharedInstance();
        const auto status = dict.loadStatus();
        if (!status.loaded) {
            std::string tried;
            for (size_t i = 0; i < status.triedPaths.size(); ++i) {
                if (i != 0) {
                    tried += ", ";
                }
                tried += status.triedPaths[i];
            }
            FCITX_WARN() << "Vipy could not load a Vietnamese spelling dictionary; "
                            "spell checking will accept all words. Tried: "
                         << tried;
            return;
        }

        if (status.wordCount == 0) {
            FCITX_WARN() << "Vipy loaded Vietnamese spelling dictionary from "
                         << status.loadedPath
                         << " but it contains no usable words; spell checking will "
                            "accept all words";
        } else {
            FCITX_INFO() << "Vipy loaded Vietnamese spelling dictionary from "
                         << status.loadedPath << " (" << status.wordCount
                         << " words)";
        }

        if (status.ignoredDifferentConfigDir) {
            FCITX_WARN() << "Vipy ignored a different dictionary config dir '"
                         << status.ignoredConfigDir
                         << "' because the process-wide dictionary was already "
                            "initialized with '"
                         << status.initialConfigDir << "'";
        }
    });
    syncConfig();
}

void VipyState::syncConfig() {
    engine_.setInputMethod(*config_.inputMethod);
    engine_.setConfig(std::string(vietnamese::config_keys::enableLoneW),
                      *config_.enableLoneW);
    engine_.setConfig(std::string(vietnamese::config_keys::enableSpellCheck),
                      *config_.enableSpellCheck);
    engine_.setConfig(std::string(vietnamese::config_keys::enableMacro),
                      *config_.enableMacro);
    engine_.setConfig(std::string(vietnamese::config_keys::enableAutoDecompose),
                      *config_.enableAutoDecompose);
    engine_.setConfig(std::string(vietnamese::config_keys::enableModernStyle),
                      *config_.enableModernStyle);
    engine_.setConfig(std::string(vietnamese::config_keys::enableFreeMarking),
                      *config_.enableFreeMarking);
    engine_.setConfig(std::string(vietnamese::config_keys::enableAutoNonVnRestore),
                      *config_.enableAutoNonVnRestore);
    engine_.setConfig(std::string(vietnamese::config_keys::enableCapitalizeMacro),
                      *config_.enableCapitalizeMacro);
    if (customKeymap_) {
        std::vector<std::pair<std::string, std::string>> keymap;
        keymap.reserve(customKeymap_->customKeymap->size());
        for (const auto &entry : *customKeymap_->customKeymap) {
            keymap.emplace_back(*entry.key, *entry.value);
        }
        engine_.setCustomKeymap(keymap);
    }
    engine_.setMacroFile(macroFilePath(userConfigDir()));
    charset_ = vietnamese::charsetFromName(*config_.outputCharset);
}

void VipyState::commitText(const std::string &text) {
    if (ic_ && !text.empty()) {
        ic_->commitString(vietnamese::convert(text, charset_));
    }
}

void VipyState::keyEvent(fcitx::KeyEvent &event) {
    if (event.isRelease() || event.key().isModifier()) {
        return;
    }

    // Restore the last word exactly as typed, like bamboo's Shift+Space.
    if (!engine_.preedit().empty() &&
        event.key().checkKeyList(*config_.restoreKeyStroke)) {
        engine_.restoreKeyStroke();
        event.filterAndAccept();
        updatePreedit();
        return;
    }

    auto states = event.key().states();

    bool hasHotKeyModifier = states.test(fcitx::KeyState::Ctrl) ||
                             states.test(fcitx::KeyState::Alt) ||
                             states.test(fcitx::KeyState::Super);

    if (hasHotKeyModifier) {
        if (!engine_.preedit().empty()) {
            commitAndReset();
        }
        return;
    }

    std::string key_str = keyToken(event.key().sym());
    if (key_str.empty()) {
        return;
    }

    auto result = engine_.processKey(key_str);

    if (!result.consumed) {
        // Engine co the da tu commit + reset (Space/Enter/Nav/dau cau).
        // Phai xuat ket qua commit trong result, khong duoc bo qua.
        if (!result.commit.empty()) {
            commitText(result.commit);
        } else if (!engine_.preedit().empty()) {
            commitAndReset();
        }
        updatePreedit();
        return;
    }

    event.filterAndAccept();

    if (!result.commit.empty()) {
        commitText(result.commit);
    }

    updatePreedit();
}

void VipyState::reset() {
    engine_.reset();
    updatePreedit();
}

void VipyState::commitAndReset(const std::string &suffix) {
    std::string text = engine_.commitAndReset() + suffix;

    commitText(text);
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
    fcitx::TextFormatFlags formatFlags;
    if (useClientPreedit && *config_.enableDisplayUnderline) {
        formatFlags = fcitx::TextFormatFlag::Underline;
    }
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