#pragma once

#include "vietnamese_phonology.hpp"

#include <string>
#include <unordered_map>

namespace vipy::vietnamese {
enum class ActionType { None, Mark, Tone, ToggleMark, ToggleTone, LoneW };
struct Action { int value = 0; ActionType type = ActionType::None; };

class InputSchema {
public:
    virtual ~InputSchema() = default;
    virtual std::string name() const = 0;
    virtual Action match(const std::string &, const std::string &) const;
    int isMark(const std::string &) const;
    int isTone(const std::string &) const;
protected:
    std::unordered_map<std::string,int> tones_;
    std::unordered_map<std::string,int> marks_;
    std::unordered_map<std::string,int> pairs_;
    VietnamesePhonology phon_;
};
class TelexSchema final : public InputSchema {
public:
    explicit TelexSchema(bool loneW = true);
    std::string name() const override { return "telex"; }
    Action match(const std::string &, const std::string &) const override;
    void setLoneW(bool enabled) { loneW_ = enabled; }
private:
    bool loneW_;
};
class VNISchema final : public InputSchema {
public:
    VNISchema();
    std::string name() const override { return "vni"; }
};
} // namespace vipy::vietnamese
