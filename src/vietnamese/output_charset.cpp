#include "output_charset.hpp"
#include "unicode.hpp"

#include <unordered_map>

namespace vipy::vietnamese {

namespace {

#include "output_charset_tables.inc"

const std::unordered_map<char32_t, std::string> *
tablesFor(Charset charset) {
    switch (charset) {
    case Charset::Tcvn3Abc: return &tcvn3Map;
    case Charset::VniWindows: return &vniMap;
    case Charset::Viqr: return &viqrMap;
    case Charset::Bkhcm2: return &bkhcm2Map;
    case Charset::UnicodeCStringHex: return &chexMap;
    case Charset::NcrDecimal: return &ncrMap;
    case Charset::Unicode: break;
    }
    return nullptr;
}

} // namespace

Charset charsetFromName(std::string_view name) {
    for (size_t i = 0; i < charsetNames.size(); ++i) {
        if (charsetNames[i] == name) {
            return static_cast<Charset>(i);
        }
    }
    return Charset::Unicode;
}

std::string_view charsetName(Charset charset) {
    const auto index = static_cast<size_t>(charset);
    return index < charsetNames.size() ? charsetNames[index] : charsetNames[0];
}

std::string convert(std::string_view utf8, Charset charset) {
    if (charset == Charset::Unicode) {
        return std::string(utf8);
    }
    const auto *table = tablesFor(charset);
    if (!table) {
        return std::string(utf8);
    }

    std::string out;
    out.reserve(utf8.size());
    for (char32_t cp : unicode::fromUtf8(std::string(utf8))) {
        if (auto it = table->find(cp); it != table->end()) {
            out += it->second;
        } else {
            out += unicode::toUtf8(std::u32string{cp});
        }
    }
    return out;
}

std::string convert(std::string_view utf8, std::string_view charsetName) {
    return convert(utf8, charsetFromName(charsetName));
}

} // namespace vipy::vietnamese
