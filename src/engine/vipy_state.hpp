#ifndef VIPY_STATE_HPP
#define VIPY_STATE_HPP

#include "../vietnamese/vietnamese_input_method.hpp"
#include "vipy_config.hpp"

#include <fcitx/event.h>
#include <fcitx/inputcontextproperty.h>

#include <string>

namespace vipy::fcitx_wrapper {

class VipyState final : public fcitx::InputContextProperty {
public:
    VipyState(VipyConfig *config, fcitx::InputContext *ic);

    void keyEvent(fcitx::KeyEvent &event);
    void reset();
    void syncConfig();
    void commitAndReset(const std::string &suffix = {});

private:
    void updatePreedit();
    void backspace(fcitx::KeyEvent &event);

    vietnamese::VietnameseInputMethod engine_;
    VipyConfig &config_;
    fcitx::InputContext *ic_;
    std::string current_;
    int cursor_ = 0;
};

} // namespace vipy::fcitx_wrapper

#endif // VIPY_STATE_HPP
