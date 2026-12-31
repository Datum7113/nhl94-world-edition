#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace nhl94_world {

// Decode one UTF-8 code point and advance index. Returns false at end of text.
// An invalid sequence yields U+FFFD and advances one byte.
bool utf8_next(const std::string& text, std::size_t& index, std::uint32_t& cp);

std::vector<std::uint32_t> utf8_codepoints(const std::string& text);

// Uppercase one Latin code point. ß becomes SS and ŉ becomes 'N.
void latin_toupper_append(std::uint32_t cp, std::vector<std::uint32_t>& out);

// ASCII fold for one code point. Unknown non-ASCII yields an empty string.
std::string transliterate_codepoint(std::uint32_t cp);
std::string transliterate_utf8(const std::string& text);

// True when the picker bitmap font can draw this code point as-is.
// Callers uppercase first. Ligatures that expand to two letters return false.
bool picker_has_glyph(std::uint32_t cp);

// Code points the picker should draw: uppercase, real glyphs when available,
// otherwise the ASCII transliteration. Never emits '?' for a non-ASCII letter.
std::vector<std::uint32_t> picker_draw_codepoints(const std::string& utf8);

}  // namespace nhl94_world
