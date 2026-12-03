#include "vietnamese/output_charset.hpp"

#include <iostream>
#include <string>

using vipy::vietnamese::Charset;
using vipy::vietnamese::charsetFromName;
using vipy::vietnamese::charsetName;
using vipy::vietnamese::charsetNames;
using vipy::vietnamese::convert;

namespace {

int failures = 0;

void check(bool condition, const char *message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

void checkEqual(const std::string &actual, const std::string &expected,
                const char *message) {
    if (actual != expected) {
        std::cerr << "FAIL: " << message << "\n  expected: [" << expected
                  << "]\n  actual:   [" << actual << "]\n";
        ++failures;
    }
}

} // namespace

int main() {
    // The persisted charset list is fixed, ordered and exactly seven entries.
    check(charsetNames.size() == 7, "charset list has seven entries");
    check(charsetNames[0] == "Unicode", "charset 0 is Unicode");
    check(charsetNames[1] == "TCVN3 (ABC)", "charset 1 is TCVN3");
    check(charsetNames[2] == "VNI Windows", "charset 2 is VNI Windows");
    check(charsetNames[3] == "VIQR", "charset 3 is VIQR");
    check(charsetNames[4] == "BKHCM 2", "charset 4 is BKHCM 2");
    check(charsetNames[5] == "Unicode C string Hex", "charset 5 is C hex");
    check(charsetNames[6] == "NCR Decimal", "charset 6 is NCR decimal");

    for (size_t i = 0; i < charsetNames.size(); ++i) {
        const Charset charset = charsetFromName(charsetNames[i]);
        check(static_cast<size_t>(charset) == i, "name maps to enum index");
        check(charsetName(charset) == charsetNames[i], "enum maps back to name");
    }

    // A stale/unknown name must never lose text.
    check(charsetFromName("VISCII") == Charset::Unicode,
          "unknown charset falls back to Unicode");
    check(charsetFromName("") == Charset::Unicode,
          "empty charset falls back to Unicode");

    // Unicode is an identity copy, ASCII included.
    const std::string sample = "đường abc XYZ 123";
    checkEqual(convert(sample, Charset::Unicode), sample,
               "Unicode conversion is identity");
    checkEqual(convert(sample, "Unicode"), sample,
               "Unicode conversion by name is identity");

    // Exact table samples for a Vietnamese word containing đ, ư and ờ.
    const std::string word = "đường";
    checkEqual(convert(word, Charset::Tcvn3Abc), "\u00AE\u00AD\u00EAng",
               "TCVN3 sample");
    checkEqual(convert(word, Charset::VniWindows),
               "\u00F1\u00F6\u00F4\u00F8ng", "VNI Windows sample");
    checkEqual(convert(word, Charset::Viqr), "ddu+o+`ng", "VIQR sample");
    checkEqual(convert(word, Charset::Bkhcm2),
               "\u00E0\u00FB\u00FA\u00E2ng", "BKHCM 2 sample");
    checkEqual(convert(word, Charset::UnicodeCStringHex),
               "\\x111\\x1B0\\x1EDDng", "Unicode C string Hex sample");
    checkEqual(convert(word, Charset::NcrDecimal),
               "&#273;&#432;&#7901;ng", "NCR Decimal sample");

    // Uppercase letters use the same table.
    checkEqual(convert("\u0110\u01AF\u1EDC", Charset::Viqr), "DDU+O+`",
               "VIQR uppercase sample");

    // Characters outside the table pass through unchanged.
    checkEqual(convert("hello, world!", Charset::NcrDecimal), "hello, world!",
               "ASCII passes through");
    checkEqual(convert("\u4F60\u597D", Charset::Tcvn3Abc), "\u4F60\u597D",
               "non-Vietnamese passes through");

    // Empty input stays empty for every charset.
    for (auto name : charsetNames) {
        checkEqual(convert("", name), "", "empty input stays empty");
    }

    if (failures != 0) {
        std::cerr << failures << " charset check(s) failed\n";
        return 1;
    }
    std::cout << "vipy charset: all checks passed\n";
    return 0;
}
