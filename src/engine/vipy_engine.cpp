#include "vipy_engine.hpp"

#include <fcitx/addonmanager.h>
#include <fcitx/inputcontext.h>
#include <fcitx/statusarea.h>
#include <fcitx/userinterfacemanager.h>
#include <fcitx-config/iniparser.h>
#include <fcitx-utils/log.h>

#include <filesystem>

namespace vipy::fcitx_wrapper {

namespace {
constexpr const char *kConfigFile = "addon/vipy.conf";
constexpr const char *kCustomKeymapFile = "conf/vipy-custom-keymap.conf";
} // namespace

VietnameseInputMethodEngine::VietnameseInputMethodEngine(fcitx::Instance *instance)
    : instance_(instance),
      stateFactory_([this](fcitx::InputContext &ic) {
          return new VipyState(&config_, &customKeymap_, &ic);
      }),
      telexAction_(
          "Telex", [this] { return *config_.inputMethod == InputMethod::Telex; },
          [this](auto *ic) { switchMode(InputMethod::Telex, ic); }),
      vniAction_(
          "VNI", [this] { return *config_.inputMethod == InputMethod::Vni; },
          [this](auto *ic) { switchMode(InputMethod::Vni, ic); }),
      spellCheckAction_("Spell check", [this] { return *config_.enableSpellCheck; },
                        [this] {
                            config_.enableSpellCheck.setValue(
                                !*config_.enableSpellCheck);
                            applyConfig();
                        }),
      macroAction_("Macros", [this] { return *config_.enableMacro; }, [this] {
          config_.enableMacro.setValue(!*config_.enableMacro);
          applyConfig();
      }) {
    config_.outputCharset.annotation().setList(charsetList());
    for (std::string_view name : vietnamese::charsetNames) {
        const std::string charset(name);
        auto action = std::make_unique<ModeAction>(
            charset,
            [this, charset] { return *config_.outputCharset == charset; },
            [this, charset](fcitx::InputContext *ic) {
                switchCharset(charset, ic);
            });
        action->setIconName({});
        charsetActions_.push_back(std::move(action));
    }
    reloadConfig();
    registerProperties();
    setupActions();
    updateActions();
    initialized_ = true;
}

void VietnameseInputMethodEngine::registerProperties() {
    instance_->inputContextManager().registerProperty("VipyState", &stateFactory_);
}

void VietnameseInputMethodEngine::setupActions() {
    auto &ui = instance_->userInterfaceManager();
    bool registered =
        ui.registerAction("vipy-input-method", &modeAction_) &&
        ui.registerAction("vipy-input-method-telex", &telexAction_) &&
        ui.registerAction("vipy-input-method-vni", &vniAction_) &&
        ui.registerAction("vipy-charset", &charsetAction_) &&
        ui.registerAction("vipy-enable-spell-check", &spellCheckAction_) &&
        ui.registerAction("vipy-enable-macro", &macroAction_);
    for (size_t i = 0; i < charsetActions_.size(); ++i) {
        registered =
            ui.registerAction(
                "vipy-charset-" + std::string(vietnamese::charsetNames[i]),
                charsetActions_[i].get()) &&
            registered;
    }
    if (!registered) {
        FCITX_ERROR() << "Failed to register Vipy input method actions";
    }

    modeMenu_.addAction(&telexAction_);
    modeMenu_.addAction(&vniAction_);
    modeAction_.setShortText("Input Method");
    modeAction_.setIcon("document-edit");
    modeAction_.setMenu(&modeMenu_);

    for (auto &action : charsetActions_) {
        charsetMenu_.addAction(action.get());
    }
    charsetAction_.setShortText("Output charset");
    charsetAction_.setIcon("character-set");
    charsetAction_.setMenu(&charsetMenu_);

    spellCheckAction_.setIconName("tools-check-spelling");
    spellCheckAction_.setShortTexts("Spell Check Enabled",
                                    "Spell Check Disabled");
    macroAction_.setIconName("edit-find");
    macroAction_.setShortTexts("Macro Enabled", "Macro Disabled");
}

const fcitx::Configuration *VietnameseInputMethodEngine::getConfig() const {
    return &config_;
}

void VietnameseInputMethodEngine::setConfig(const fcitx::RawConfig &config) {
    config_.load(config, true);
    resetAllStates();
    saveConfig();
    updateActions();
}

void VietnameseInputMethodEngine::reloadConfig() {
    readAsIni(config_, fcitx::StandardPathsType::Config, kConfigFile);
    readAsIni(customKeymap_, fcitx::StandardPathsType::Config,
              kCustomKeymapFile);
    if (initialized_) {
        resetAllStates();
        updateActions();
    }
}

const fcitx::Configuration *
VietnameseInputMethodEngine::getSubConfig(const std::string &path) const {
    if (path == "custom_keymap") {
        return &customKeymap_;
    }
    return nullptr;
}

void VietnameseInputMethodEngine::setSubConfig(
    const std::string &path, const fcitx::RawConfig &config) {
    if (path != "custom_keymap") {
        return;
    }
    customKeymap_.load(config, true);
    if (!safeSaveAsIni(customKeymap_, fcitx::StandardPathsType::Config,
                       kCustomKeymapFile)) {
        FCITX_ERROR() << "Failed to save Vipy custom keymap";
    }
    resetAllStates();
}

void VietnameseInputMethodEngine::applyConfig() {
    resetAllStates();
    saveConfig();
    updateActions();
}

void VietnameseInputMethodEngine::updateActions() {
    instance_->inputContextManager().foreach([this](fcitx::InputContext *ic) {
        modeAction_.update(ic);
        telexAction_.update(ic);
        vniAction_.update(ic);
        charsetAction_.update(ic);
        for (auto &action : charsetActions_) {
            action->update(ic);
        }
        spellCheckAction_.update(ic);
        macroAction_.update(ic);
        return true;
    });
}

void VietnameseInputMethodEngine::saveConfig() {
    if (!safeSaveAsIni(config_, fcitx::StandardPathsType::Config,
                      kConfigFile)) {
        FCITX_ERROR() << "Failed to save Vipy configuration";
    }
}

std::string VietnameseInputMethodEngine::subMode(const fcitx::InputMethodEntry &,
                                                 fcitx::InputContext &) {
    return InputMethodToString(*config_.inputMethod);
}

std::string VietnameseInputMethodEngine::subModeIconImpl(
    const fcitx::InputMethodEntry &, fcitx::InputContext &) {
    static const std::filesystem::path iconRoot(VIPY_ICON_ROOT);
    static const IconSearchPaths paths{
        {(iconRoot / "22x22/status").string(),
         (iconRoot / "24x24/status").string(),
         (iconRoot / "scalable/status").string(),
         (iconRoot / "scalable/apps").string()},
        FCITX_VIPY_ICON_DIR};
    return resolveIconPath({"fcitx-vipy"}, paths);
}

void VietnameseInputMethodEngine::activate(const fcitx::InputMethodEntry &,
                                           fcitx::InputContextEvent &event) {
    if (auto *ic = event.inputContext()) {
        ic->statusArea().addAction(fcitx::StatusGroup::InputMethod,
                                   &modeAction_);
        ic->statusArea().addAction(fcitx::StatusGroup::InputMethod,
                                   &charsetAction_);
        ic->statusArea().addAction(fcitx::StatusGroup::InputMethod,
                                   &spellCheckAction_);
        ic->statusArea().addAction(fcitx::StatusGroup::InputMethod,
                                   &macroAction_);
    }
}

void VietnameseInputMethodEngine::deactivate(
    const fcitx::InputMethodEntry &, fcitx::InputContextEvent &event) {
    if (auto *ic = event.inputContext()) {
        ic->propertyFor(&stateFactory_)->commitAndReset();
    }
}

void VietnameseInputMethodEngine::reset(const fcitx::InputMethodEntry &,
                                        fcitx::InputContextEvent &event) {
    resetState(event.inputContext());
}

void VietnameseInputMethodEngine::keyEvent(const fcitx::InputMethodEntry &,
                                           fcitx::KeyEvent &event) {
    auto *ic = event.inputContext();
    if (ic) {
        ic->propertyFor(&stateFactory_)->keyEvent(event);
    }
}

void VietnameseInputMethodEngine::invokeActionImpl(
    const fcitx::InputMethodEntry &, fcitx::InvokeActionEvent &) {
    // V3 exists for candidate/action integration. Vipy intentionally has no
    // candidate UI (same observable behaviour as fcitx5-bamboo): ignore
    // invoke-action events instead of committing or filtering them.
}

void VietnameseInputMethodEngine::switchMode(InputMethod mode,
                                             fcitx::InputContext *ic) {
    if (*config_.inputMethod == mode) {
        return;
    }
    if (ic) {
        ic->propertyFor(&stateFactory_)->commitAndReset();
    }
    config_.inputMethod.setValue(mode);
    resetAllStates();
    safeSaveAsIni(config_, fcitx::StandardPathsType::Config,
                  kConfigFile);
    updateActions();
}

void VietnameseInputMethodEngine::switchCharset(const std::string &name,
                                                fcitx::InputContext *ic) {
    if (*config_.outputCharset == name) {
        return;
    }
    if (ic) {
        ic->propertyFor(&stateFactory_)->commitAndReset();
    }
    config_.outputCharset.setValue(name);
    resetAllStates();
    safeSaveAsIni(config_, fcitx::StandardPathsType::Config,
                  kConfigFile);
    updateActions();
}

void VietnameseInputMethodEngine::resetState(fcitx::InputContext *ic) {
    if (ic) {
        ic->propertyFor(&stateFactory_)->reset();
    }
}

void VietnameseInputMethodEngine::resetAllStates() {
    instance_->inputContextManager().foreach([this](fcitx::InputContext *ic) {
        auto *state = ic->propertyFor(&stateFactory_);
        state->commitAndReset();   // commit truoc, thay cho syncConfig + reset
        state->syncConfig();
        return true;
    });
}

} // namespace vipy::fcitx_wrapper
