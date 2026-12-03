#ifndef VIPY_MODE_ACTION_HPP
#define VIPY_MODE_ACTION_HPP

#include <fcitx/action.h>

#include <functional>
#include <string>
#include <utility>

namespace vipy::fcitx_wrapper {

class ModeAction final : public fcitx::Action {
public:
    ModeAction(std::string text, std::function<bool()> checked,
               std::function<void(fcitx::InputContext *)> activate);
    std::string shortText(fcitx::InputContext *) const override;
    std::string icon(fcitx::InputContext *) const override;
    bool isChecked(fcitx::InputContext *) const override;
    void activate(fcitx::InputContext *ic) override;
    void setIconName(std::string icon) { icon_ = std::move(icon); }

private:
    std::string text_;
    std::string icon_ = "fcitx-vipy";
    std::function<bool()> checked_;
    std::function<void(fcitx::InputContext *)> activate_;
};

class ToggleAction final : public fcitx::Action {
public:
    ToggleAction(std::string text, std::function<bool()> checked,
                 std::function<void()> toggle);
    std::string shortText(fcitx::InputContext *) const override;
    std::string icon(fcitx::InputContext *) const override;
    bool isChecked(fcitx::InputContext *) const override;
    void activate(fcitx::InputContext *) override;
    void setIconName(std::string icon) { icon_ = std::move(icon); }
    void setShortTexts(std::string enabled, std::string disabled) {
        enabledText_ = std::move(enabled);
        disabledText_ = std::move(disabled);
    }

private:
    std::string text_;
    std::string icon_ = "fcitx-vipy";
    std::string enabledText_;
    std::string disabledText_;
    std::function<bool()> checked_;
    std::function<void()> toggle_;
};

} // namespace vipy::fcitx_wrapper

#endif // VIPY_MODE_ACTION_HPP
