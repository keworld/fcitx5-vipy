#ifndef VIPY_ENGINE_HPP
#define VIPY_ENGINE_HPP

#include "mode_action.hpp"
#include "vipy_state.hpp"
#include "vipy_config.hpp"
#include "vipy_custom_keymap.hpp"
#include "../fcitx5/vipy-icon-resolver.hpp"

#include <fcitx/inputmethodengine.h>
#include <fcitx/instance.h>
#include <fcitx/menu.h>

#include <memory>
#include <vector>

namespace vipy::fcitx_wrapper {

class VietnameseInputMethodEngine final : public fcitx::InputMethodEngineV3 {
public:
    explicit VietnameseInputMethodEngine(fcitx::Instance *instance);

    const fcitx::Configuration *getConfig() const override;
    void setConfig(const fcitx::RawConfig &config) override;
    void reloadConfig() override;
    const fcitx::Configuration *getSubConfig(const std::string &path) const override;
    void setSubConfig(const std::string &path,
                      const fcitx::RawConfig &config) override;
    std::string subMode(const fcitx::InputMethodEntry &,
                        fcitx::InputContext &) override;
    std::string subModeIconImpl(const fcitx::InputMethodEntry &,
                                fcitx::InputContext &) override;
    void activate(const fcitx::InputMethodEntry &,
                  fcitx::InputContextEvent &event) override;
    void deactivate(const fcitx::InputMethodEntry &,
                    fcitx::InputContextEvent &event) override;
    void reset(const fcitx::InputMethodEntry &,
               fcitx::InputContextEvent &event) override;
    void keyEvent(const fcitx::InputMethodEntry &,
                  fcitx::KeyEvent &event) override;
    void invokeActionImpl(const fcitx::InputMethodEntry &,
                          fcitx::InvokeActionEvent &event) override;

private:
    void setupActions();
    void registerProperties();
    void switchMode(InputMethod mode, fcitx::InputContext *ic);
    void switchCharset(const std::string &name, fcitx::InputContext *ic);
    void applyConfig();
    void updateActions();
    void saveConfig();
    void resetState(fcitx::InputContext *ic);
    void resetAllStates();

    fcitx::Instance *instance_;
    VipyConfig config_;
    VipyCustomKeymap customKeymap_;
    fcitx::FactoryFor<VipyState> stateFactory_;
    fcitx::Menu modeMenu_;
    fcitx::SimpleAction modeAction_;
    ModeAction telexAction_;
    ModeAction vniAction_;
    fcitx::Menu charsetMenu_;
    fcitx::SimpleAction charsetAction_;
    std::vector<std::unique_ptr<ModeAction>> charsetActions_;
    ToggleAction spellCheckAction_;
    ToggleAction macroAction_;
    bool initialized_ = false;
};

} // namespace vipy::fcitx_wrapper

#endif // VIPY_ENGINE_HPP
