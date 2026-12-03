#ifndef VIPY_CONFIG_HPP
#define VIPY_CONFIG_HPP

#include <fcitx-config/configuration.h>
#include <fcitx-config/enum.h>
#include <fcitx-config/option.h>
#include <fcitx-config/rawconfig.h>
#include <fcitx-utils/key.h>

#include <string>
#include <utility>
#include <vector>

#include "../vietnamese/output_charset.hpp"
#include "input_method.hpp"

namespace vipy {

FCITX_CONFIG_ENUM_NAME(InputMethod, "Telex", "VNI", "Custom");

// Same contract as bamboo: a string option rendered as a fixed combo box.
struct StringListAnnotation : public fcitx::EnumAnnotation {
    void setList(std::vector<std::string> list) { list_ = std::move(list); }
    const std::vector<std::string> &list() const { return list_; }
    void dumpDescription(fcitx::RawConfig &config) const {
        fcitx::EnumAnnotation::dumpDescription(config);
        for (size_t i = 0; i < list_.size(); ++i) {
            config.setValueByPath("Enum/" + std::to_string(i), list_[i]);
        }
    }

private:
    std::vector<std::string> list_;
};

inline std::vector<std::string> charsetList() {
    std::vector<std::string> out;
    out.reserve(vietnamese::charsetNames.size());
    for (std::string_view name : vietnamese::charsetNames) {
        out.emplace_back(name);
    }
    return out;
}

FCITX_CONFIGURATION(
    VipyConfig,
    fcitx::Option<InputMethod> inputMethod{
        this, "InputMethod", "Input Method", InputMethod::Telex};
    fcitx::Option<bool> enableLoneW{
        this, "EnableLoneW", "Enable lone w", true};
    fcitx::Option<bool> enableSpellCheck{
        this, "EnableSpellCheck", "Enable spell checking", true};
    fcitx::Option<bool> enableMacro{
        this, "EnableMacro", "Enable macros", true};
    fcitx::Option<bool> enableAutoDecompose{
        this, "EnableAutoDecompose", "Enable automatic decomposition", true};
    fcitx::Option<bool> enableModernStyle{
        this, "ModernStyle", "Use oà, uý (instead of òa, úy)", false};
    fcitx::Option<bool> enableFreeMarking{
        this, "FreeMarking", "Allow type with more freedom", true};
    fcitx::Option<bool> enableAutoNonVnRestore{
        this, "AutoNonVnRestore", "Auto restore keys with invalid words", true};
    fcitx::OptionWithAnnotation<std::string, StringListAnnotation>
        outputCharset{this, "OutputCharset", "Output charset", "Unicode"};
    fcitx::Option<bool> enableDisplayUnderline{
        this, "DisplayUnderline", "Underline the preedit text", true};
    fcitx::Option<bool> enableCapitalizeMacro{
        this, "CapitalizeMacro", "Capitalize macro", true};
    fcitx::KeyListOption restoreKeyStroke{
        this,
        "RestoreKeyStroke",
        "Restore Key Stroke",
        {},
        fcitx::KeyListConstrain()};
    fcitx::SubConfigOption customKeymap{
        this,
        "CustomKeymap",
        "Custom Keymap",
        "fcitx://config/addon/vipy/custom_keymap"};
);

} // namespace vipy

#endif // VIPY_CONFIG_HPP
