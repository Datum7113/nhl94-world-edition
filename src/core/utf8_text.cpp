#include "nhl94_world/utf8_text.hpp"

namespace nhl94_world {
namespace {

bool continuation(const std::string& text, std::size_t index, int& value) {
    if (index >= text.size()) {
        return false;
    }
    const unsigned char b = static_cast<unsigned char>(text[index]);
    if ((b & 0xC0) != 0x80) {
        return false;
    }
    value = b & 0x3F;
    return true;
}

const char* latin1_fold(std::uint32_t cp) {
    static const char* kFold[] = {
        "A",  "A",  "A",  "A",  "A",  "A",  "AE", "C",  "E",  "E",  "E",  "E",  "I",  "I",
        "I",  "I",  "D",  "N",  "O",  "O",  "O",  "O",  "O",  "x",  "O",  "U",  "U",  "U",
        "U",  "Y",  "TH", "ss", "a",  "a",  "a",  "a",  "a",  "a",  "ae", "c",  "e",  "e",
        "e",  "e",  "i",  "i",  "i",  "i",  "d",  "n",  "o",  "o",  "o",  "o",  "o",  "/",
        "o",  "u",  "u",  "u",  "u",  "y",  "th", "y",
    };
    if (cp < 0xC0 || cp > 0xFF) {
        return nullptr;
    }
    return kFold[cp - 0xC0];
}

const char* latin_ext_a_fold(std::uint32_t cp) {
    static const char* kFold[] = {
        "A",  "a",  "A",  "a",  "A",  "a",  "C",  "c",  "C",  "c",  "C",  "c",  "C",  "c",
        "D",  "d",  "D",  "d",  "E",  "e",  "E",  "e",  "E",  "e",  "E",  "e",  "E",  "e",
        "G",  "g",  "G",  "g",  "G",  "g",  "G",  "g",  "H",  "h",  "H",  "h",  "I",  "i",
        "I",  "i",  "I",  "i",  "I",  "i",  "I",  "i",  "IJ", "ij", "J",  "j",  "K",  "k",
        "k",  "L",  "l",  "L",  "l",  "L",  "l",  "L",  "l",  "L",  "l",  "N",  "n",  "N",
        "n",  "N",  "n",  "'n", "N",  "n",  "O",  "o",  "O",  "o",  "O",  "o",  "OE", "oe",
        "R",  "r",  "R",  "r",  "R",  "r",  "S",  "s",  "S",  "s",  "S",  "s",  "S",  "s",
        "T",  "t",  "T",  "t",  "T",  "t",  "U",  "u",  "U",  "u",  "U",  "u",  "U",  "u",
        "U",  "u",  "U",  "u",  "W",  "w",  "Y",  "y",  "Y",  "Z",  "z",  "Z",  "z",  "Z",
        "z",  "s",
    };
    if (cp < 0x100 || cp > 0x17F) {
        return nullptr;
    }
    return kFold[cp - 0x100];
}

const char* latin1_punct_fold(std::uint32_t cp) {
    switch (cp) {
        case 0x00A0:
            return " ";
        case 0x00A1:
            return "!";
        case 0x00A2:
            return "c";
        case 0x00A3:
            return "L";
        case 0x00A5:
            return "Y";
        case 0x00A7:
            return "S";
        case 0x00A9:
            return "(c)";
        case 0x00AA:
            return "a";
        case 0x00AB:
            return "<<";
        case 0x00AE:
            return "(r)";
        case 0x00B0:
            return "o";
        case 0x00B1:
            return "+/-";
        case 0x00B2:
            return "2";
        case 0x00B3:
            return "3";
        case 0x00B5:
            return "u";
        case 0x00B7:
            return ".";
        case 0x00B9:
            return "1";
        case 0x00BA:
            return "o";
        case 0x00BB:
            return ">>";
        case 0x00BC:
            return "1/4";
        case 0x00BD:
            return "1/2";
        case 0x00BE:
            return "3/4";
        case 0x00BF:
            return "?";
        default:
            return nullptr;
    }
}

bool is_latin_letter(std::uint32_t cp) {
    if (cp >= 'A' && cp <= 'Z') {
        return true;
    }
    if (cp >= 0xC0 && cp <= 0xD6) {
        return true;
    }
    if (cp >= 0xD8 && cp <= 0xDE) {
        return true;
    }
    if (cp == 0xDF || cp == 0x178) {
        return true;
    }
    if (cp >= 0x100 && cp <= 0x17F) {
        return true;
    }
    return false;
}

}  // namespace

bool utf8_next(const std::string& text, std::size_t& index, std::uint32_t& cp) {
    if (index >= text.size()) {
        return false;
    }
    const unsigned char c = static_cast<unsigned char>(text[index]);
    if (c < 0x80) {
        cp = c;
        ++index;
        return true;
    }
    int b1 = 0;
    int b2 = 0;
    int b3 = 0;
    if ((c & 0xE0) == 0xC0 && c >= 0xC2 && continuation(text, index + 1, b1)) {
        cp = (static_cast<std::uint32_t>(c & 0x1F) << 6) | static_cast<std::uint32_t>(b1);
        index += 2;
        return true;
    }
    if ((c & 0xF0) == 0xE0 && continuation(text, index + 1, b1) &&
        continuation(text, index + 2, b2)) {
        const std::uint32_t value = (static_cast<std::uint32_t>(c & 0x0F) << 12) |
                                    (static_cast<std::uint32_t>(b1) << 6) |
                                    static_cast<std::uint32_t>(b2);
        const bool overlong = value < 0x800;
        const bool surrogate = value >= 0xD800 && value <= 0xDFFF;
        if (!overlong && !surrogate) {
            cp = value;
            index += 3;
            return true;
        }
    }
    if ((c & 0xF8) == 0xF0 && c <= 0xF4 && continuation(text, index + 1, b1) &&
        continuation(text, index + 2, b2) && continuation(text, index + 3, b3)) {
        const std::uint32_t value = (static_cast<std::uint32_t>(c & 0x07) << 18) |
                                    (static_cast<std::uint32_t>(b1) << 12) |
                                    (static_cast<std::uint32_t>(b2) << 6) |
                                    static_cast<std::uint32_t>(b3);
        if (value >= 0x10000 && value <= 0x10FFFF) {
            cp = value;
            index += 4;
            return true;
        }
    }
    cp = 0xFFFD;
    ++index;
    return true;
}

std::vector<std::uint32_t> utf8_codepoints(const std::string& text) {
    std::vector<std::uint32_t> out;
    std::size_t index = 0;
    std::uint32_t cp = 0;
    while (utf8_next(text, index, cp)) {
        out.push_back(cp);
    }
    return out;
}

void latin_toupper_append(std::uint32_t cp, std::vector<std::uint32_t>& out) {
    if (cp >= 'a' && cp <= 'z') {
        out.push_back(cp - 'a' + 'A');
        return;
    }
    if (cp >= 0xE0 && cp <= 0xF6) {
        out.push_back(cp - 0x20);
        return;
    }
    if (cp >= 0xF8 && cp <= 0xFE) {
        out.push_back(cp - 0x20);
        return;
    }
    if (cp == 0xFF) {
        out.push_back(0x178);
        return;
    }
    if (cp == 0xDF) {
        out.push_back('S');
        out.push_back('S');
        return;
    }
    if (cp == 0x131) {
        out.push_back('I');
        return;
    }
    if (cp == 0x138) {
        out.push_back('K');
        return;
    }
    if (cp == 0x17F) {
        out.push_back('S');
        return;
    }
    if (cp == 0x149) {
        out.push_back('\'');
        out.push_back('N');
        return;
    }
    if (cp >= 0x100 && cp <= 0x137 && (cp % 2 == 1) && cp != 0x131) {
        out.push_back(cp - 1);
        return;
    }
    if (cp >= 0x13A && cp <= 0x148 && (cp % 2 == 0)) {
        out.push_back(cp - 1);
        return;
    }
    if (cp >= 0x14B && cp <= 0x177 && (cp % 2 == 1)) {
        out.push_back(cp - 1);
        return;
    }
    if (cp >= 0x17A && cp <= 0x17E && (cp % 2 == 0)) {
        out.push_back(cp - 1);
        return;
    }
    out.push_back(cp);
}

std::string transliterate_codepoint(std::uint32_t cp) {
    if (cp < 0x80) {
        return std::string(1, static_cast<char>(cp));
    }
    if (const char* folded = latin1_fold(cp)) {
        return folded;
    }
    if (const char* folded = latin_ext_a_fold(cp)) {
        return folded;
    }
    if (const char* folded = latin1_punct_fold(cp)) {
        return folded;
    }
    if (cp == 0x178) {
        return "Y";
    }
    return {};
}

std::string transliterate_utf8(const std::string& text) {
    std::string out;
    std::size_t index = 0;
    std::uint32_t cp = 0;
    while (utf8_next(text, index, cp)) {
        if (cp == 0xFFFD) {
            continue;
        }
        out += transliterate_codepoint(cp);
    }
    return out;
}

bool picker_has_glyph(std::uint32_t cp) {
    if (cp >= 32 && cp <= 90) {
        return true;
    }
    if (!is_latin_letter(cp)) {
        return false;
    }
    // Ligatures and sharp s expand to ASCII letters before drawing.
    if (cp == 0xC6 || cp == 0xDF || cp == 0x132 || cp == 0x152) {
        return false;
    }
    return true;
}

std::vector<std::uint32_t> picker_draw_codepoints(const std::string& utf8) {
    std::vector<std::uint32_t> upper;
    std::size_t index = 0;
    std::uint32_t cp = 0;
    while (utf8_next(utf8, index, cp)) {
        if (cp == 0xFFFD) {
            continue;
        }
        latin_toupper_append(cp, upper);
    }

    std::vector<std::uint32_t> drawn;
    for (std::uint32_t item : upper) {
        if (item == 0xC6) {
            drawn.push_back('A');
            drawn.push_back('E');
            continue;
        }
        if (item == 0x152) {
            drawn.push_back('O');
            drawn.push_back('E');
            continue;
        }
        if (item == 0x132) {
            drawn.push_back('I');
            drawn.push_back('J');
            continue;
        }
        if (picker_has_glyph(item)) {
            drawn.push_back(item);
            continue;
        }
        const std::string folded = transliterate_codepoint(item);
        for (unsigned char ch : folded) {
            if (ch >= 'a' && ch <= 'z') {
                drawn.push_back(static_cast<std::uint32_t>(ch - 'a' + 'A'));
            } else if (ch >= 32 && ch <= 90) {
                drawn.push_back(ch);
            }
        }
        // ASCII the old font cannot draw still becomes '?'. Non-ASCII never does.
        if (folded.empty() && item >= 32 && item < 127) {
            drawn.push_back('?');
        }
    }
    return drawn;
}

}  // namespace nhl94_world
