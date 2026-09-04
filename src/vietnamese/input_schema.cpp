#include "input_schema.hpp"
#include "unicode.hpp"

#include <algorithm>

namespace vipy::vietnamese {
Action InputSchema::match(const std::string &base, const std::string &key) const {
    std::string k = unicode::lower(key);
    if (base.empty()) return {};
    if (auto it=tones_.find(k); it!=tones_.end()) {
        int tone=it->second, current=phon_.wordTone(base);
        if (tone==current) return {tone,ActionType::ToggleTone};
        if (phon_.hasVowel(base)&&phon_.canGrow(base)) {
            auto toned=phon_.placeTone(base,tone); if(toned!=base) return {tone,ActionType::Tone};
        }
        return {};
    }
    if (auto it=marks_.find(k); it!=marks_.end()) {
        int mark=it->second; auto bare=phon_.stripTone(base); auto baseMarks=phon_.wordMark(bare);
        for (const auto &d : {std::string("d"),std::string("D")}) {
            auto lowerPair=unicode::lower(d)+k;
            const bool edge = bare.rfind(d, 0) == 0 ||
                              (bare.size() >= d.size() &&
                               bare.compare(bare.size() - d.size(), d.size(), d) == 0) ||
                              bare.rfind(d == "d" ? "đ" : "Đ", 0) == 0 ||
                              (bare.size() >= d.size() &&
                               bare.compare(bare.size() - d.size(), d.size(),
                                            d == "d" ? "đ" : "Đ") == 0);
            if (edge) {
                auto p=pairs_.find(lowerPair); if(p!=pairs_.end()) {
                    if(std::find(baseMarks.begin(),baseMarks.end(),p->second)!=baseMarks.end()) return {p->second,ActionType::ToggleMark};
                    if(p->second==4&&phon_.canPlaceMark(bare,4)) return {4,ActionType::Mark};
                }
            }
        }
        auto comps=phon_.vowelComponents(bare);
        for(auto it=comps.rbegin();it!=comps.rend();++it) {
            auto p=pairs_.find(*it+k); if(p!=pairs_.end()) {
                if(std::find(baseMarks.begin(),baseMarks.end(),p->second)!=baseMarks.end()) return {p->second,ActionType::ToggleMark};
                if(phon_.markPosition(bare,p->second)!=-1||phon_.canPlaceMark(bare,p->second)) return {p->second,ActionType::Mark};
            }
        }
    }
    return {};
}
int InputSchema::isMark(const std::string &key) const {
    auto k=unicode::lower(key); auto it=marks_.find(k); return it==marks_.end()?-1:it->second;
}
int InputSchema::isTone(const std::string &key) const {
    auto it=tones_.find(unicode::lower(key)); return it==tones_.end()?-1:it->second;
}
TelexSchema::TelexSchema(bool loneW):loneW_(loneW) {
    tones_={{"s",1},{"f",2},{"r",3},{"x",4},{"j",5}};
    marks_={{"w",1},{"a",2},{"e",2},{"o",2},{"d",4}};
    pairs_={{"aa",2},{"aw",1},{"ee",2},{"oo",2},{"ow",3},{"uw",3},{"dd",4}};
}
Action TelexSchema::match(const std::string &base,const std::string &key) const {
    auto a=InputSchema::match(base,key); if(a.type!=ActionType::None) return a;
    if(loneW_&&unicode::lower(key)=="w") return {key=="W"?1:-1,ActionType::LoneW};
    return a;
}
VNISchema::VNISchema() {
    tones_={{"1",1},{"2",2},{"3",3},{"4",4},{"5",5}};
    marks_={{"6",2},{"7",3},{"8",1},{"9",4}};
    pairs_={{"a8",1},{"a6",2},{"e6",2},{"o6",2},{"o7",3},{"u7",3},{"d9",4}};
}
} // namespace vipy::vietnamese
