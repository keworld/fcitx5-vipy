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
} // namespace

VietnameseInputMethodEngine::VietnameseInputMethodEngine(fcitx::Instance *instance)
    : instance_(instance),
      stateFactory_([this](fcitx::InputContext &ic) {
          return new VipyState(&config_, &ic);
      }),
      telexAction_(
          "Telex", [this] { return *config_.inputMethod == InputMethod::Telex; },
          [this](auto *ic) { switchMode(InputMethod::Telex, ic); }),
      vniAction_(
          "VNI", [this] { return *config_.inputMethod == InputMethod::Vni; },
          [this](auto *ic) { switchMode(InputMethod::Vni, ic); }),
      loneWAction_("Lone w", [this] { return *config_.enableLoneW; },
                   [this] {
                       config_.enableLoneW.setValue(!*config_.enableLoneW);
                       applyConfig();
                   }),
      spellCheckAction_("Spell check", [this] { return *config_.enableSpellCheck; },
                        [this] {
                            config_.enableSpellCheck.setValue(
                                !*config_.enableSpellCheck);
                            applyConfig();
                        }),
      macroAction_("Macros", [this] { return *config_.enableMacro; }, [this] {
          config_.enableMacro.setValue(!*config_.enableMacro);
          applyConfig();
      }),
      autoDecomposeAction_(
          "Automatic decomposition",
          [this] { return *config_.enableAutoDecompose; }, [this] {
              config_.enableAutoDecompose.setValue(
                  !*config_.enableAutoDecompose);
              applyConfig();
          }) {
    config_.outputCharset.annotation().setList(charsetList());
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
    if (!ui.registerAction("vipy-input-method", &modeAction_) ||
        !ui.registerAction("vipy-input-method-telex", &telexAction_) ||
        !ui.registerAction("vipy-input-method-vni", &vniAction_) ||
        !ui.registerAction("vipy-enable-lone-w", &loneWAction_) ||
        !ui.registerAction("vipy-enable-spell-check", &spellCheckAction_) ||
        !ui.registerAction("vipy-enable-macro", &macroAction_) ||
        !ui.registerAction("vipy-enable-auto-decompose",
                           &autoDecomposeAction_)) {
        FCITX_ERROR() << "Failed to register Vipy input method actions";
    }
    modeMenu_.addAction(&telexAction_);
    modeMenu_.addAction(&vniAction_);
    modeMenu_.addAction(&loneWAction_);
    modeMenu_.addAction(&spellCheckAction_);
    modeMenu_.addAction(&macroAction_);
    modeMenu_.addAction(&autoDecomposeAction_);
    modeAction_.setShortText("Input Method");
    modeAction_.setIcon("fcitx-vipy");
    modeAction_.setMenu(&modeMenu_);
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
    if (initialized_) {
        resetAllStates();
        updateActions();
    }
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
        loneWAction_.update(ic);
        spellCheckAction_.update(ic);
        macroAction_.update(ic);
        autoDecomposeAction_.update(ic);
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
