#ifndef VIPY_STATE_HPP
#define VIPY_STATE_HPP

#include "../vietnamese/output_charset.hpp"
#include "../vietnamese/vietnamese_input_method.hpp"
#include "vipy_config.hpp"
#include "vipy_custom_keymap.hpp"

#include <fcitx/event.h>
#include <fcitx/inputcontextproperty.h>

#include <string>

namespace vipy::fcitx_wrapper {

class VipyState final : public fcitx::InputContextProperty {
public:
    VipyState(VipyConfig *config, const VipyCustomKeymap *customKeymap,
              fcitx::InputContext *ic);

    void keyEvent(fcitx::KeyEvent &event);
    void reset();
    void syncConfig();
    void commitAndReset(const std::string &suffix = {});

private:
    void updatePreedit();
    void commitText(const std::string &text);

    vietnamese::VietnameseInputMethod engine_;
    VipyConfig &config_;
    const VipyCustomKeymap *customKeymap_ = nullptr;
    fcitx::InputContext *ic_;
    vietnamese::Charset charset_ = vietnamese::Charset::Unicode;
};

} // namespace vipy::fcitx_wrapper

#endif // VIPY_STATE_HPP
