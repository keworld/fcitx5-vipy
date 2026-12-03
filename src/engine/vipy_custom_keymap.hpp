#ifndef VIPY_CUSTOM_KEYMAP_HPP
#define VIPY_CUSTOM_KEYMAP_HPP

#include <fcitx-config/configuration.h>
#include <fcitx-config/option.h>

#include <string>
#include <vector>

namespace vipy {

FCITX_CONFIGURATION(VipyKeymap,
                    fcitx::Option<std::string> key{this, "Key", "Key", ""};
                    fcitx::Option<std::string> value{this, "Value", "Value", ""};);

FCITX_CONFIGURATION(
    VipyCustomKeymap,
    fcitx::OptionWithAnnotation<std::vector<VipyKeymap>,
                                fcitx::ListDisplayOptionAnnotation>
        customKeymap{this,
                     "CustomKeymap",
                     "Custom Keymap",
                     {},
                     {},
                     {},
                     fcitx::ListDisplayOptionAnnotation("Key")};);

} // namespace vipy

#endif // VIPY_CUSTOM_KEYMAP_HPP
