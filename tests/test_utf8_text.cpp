#include "test_harness.hpp"

#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/utf8_text.hpp"
#include "nhl94_world/world_db.hpp"

#include <string>
#include <vector>

#ifndef NHL94_WORLD_DEL_JSON
#define NHL94_WORLD_DEL_JSON "data/leagues/del_2025_26.json"
#endif
#ifndef NHL94_WORLD_EXTRALIGA_JSON
#define NHL94_WORLD_EXTRALIGA_JSON "data/leagues/extraliga_2025_26.json"
#endif
#ifndef NHL94_WORLD_NL_JSON
#define NHL94_WORLD_NL_JSON "data/leagues/nl_2025_26.json"
#endif
#ifndef NHL94_WORLD_LIIGA_JSON
#define NHL94_WORLD_LIIGA_JSON "data/leagues/liiga_2025_26.json"
#endif
#ifndef NHL94_WORLD_SHL_JSON
#define NHL94_WORLD_SHL_JSON "data/leagues/shl_2025_26.json"
#endif

namespace {

const nhl94_world::Team* find_team(const nhl94_world::WorldDatabase& db, const std::string& name) {
    for (const nhl94_world::League& league : db.leagues) {
        for (const nhl94_world::Team& team : league.teams) {
            if (team.name == name) {
                return &team;
            }
        }
    }
    return nullptr;
}

bool contains_cp(const std::vector<std::uint32_t>& cps, std::uint32_t want) {
    for (std::uint32_t cp : cps) {
        if (cp == want) {
            return true;
        }
    }
    return false;
}

bool drawn_has_question_for_non_ascii(const std::string& name) {
    const std::vector<std::uint32_t> drawn = nhl94_world::picker_draw_codepoints(name);
    const std::vector<std::uint32_t> raw = nhl94_world::utf8_codepoints(name);
    bool saw_non_ascii = false;
    for (std::uint32_t cp : raw) {
        if (cp > 127) {
            saw_non_ascii = true;
        }
    }
    if (!saw_non_ascii) {
        return false;
    }
    for (std::uint32_t cp : drawn) {
        if (cp == '?') {
            return true;
        }
    }
    return drawn.empty();
}

void check_loaded_name(const char* path, const char* name, const char* folded,
                       std::uint32_t accent) {
    const nhl94_world::LoadResult loaded = nhl94_world::load_world_json_file(path);
    CHECK(loaded.ok);
    if (!loaded.ok) {
        std::fprintf(stderr, "load failed: %s\n", loaded.error.c_str());
        return;
    }
    const nhl94_world::Team* team = find_team(loaded.db, name);
    CHECK(team != nullptr);
    if (!team) {
        return;
    }
    CHECK_EQ(team->name, std::string(name));
    CHECK(contains_cp(nhl94_world::utf8_codepoints(team->name), accent));
    CHECK_EQ(nhl94_world::transliterate_utf8(team->name), std::string(folded));
    const std::vector<std::uint32_t> drawn = nhl94_world::picker_draw_codepoints(team->name);
    CHECK(contains_cp(drawn, accent) || contains_cp(drawn, accent - 0x20));
    CHECK(!drawn_has_question_for_non_ascii(team->name));
    const std::string rom = nhl94_world::ascii_fold_rom_name(team->name);
    for (unsigned char ch : rom) {
        CHECK(ch < 128);
    }
}

}  // namespace

void test_utf8_text() {
    const std::string koln = "Kölner Haie";
    const std::vector<std::uint32_t> koln_cp = nhl94_world::utf8_codepoints(koln);
    CHECK_EQ(koln_cp.size(), static_cast<std::size_t>(11));
    CHECK_EQ(koln_cp[1], 0x00F6u);
    CHECK_EQ(nhl94_world::transliterate_utf8(koln), std::string("Kolner Haie"));

    const std::string plzen = "HC Škoda Plzeň";
    const std::vector<std::uint32_t> plzen_cp = nhl94_world::utf8_codepoints(plzen);
    CHECK(contains_cp(plzen_cp, 0x0160u));
    CHECK(contains_cp(plzen_cp, 0x0148u));
    CHECK_EQ(nhl94_world::transliterate_utf8(plzen), std::string("HC Skoda Plzen"));

    CHECK_EQ(nhl94_world::transliterate_utf8("Genève-Servette HC"),
             std::string("Geneve-Servette HC"));
    CHECK_EQ(nhl94_world::transliterate_utf8("Ässät"), std::string("Assat"));
    CHECK_EQ(nhl94_world::transliterate_utf8("Kärpät"), std::string("Karpat"));
    CHECK_EQ(nhl94_world::transliterate_utf8("Brynäs IF"), std::string("Brynas IF"));
    CHECK_EQ(nhl94_world::transliterate_utf8("Luleå HF"), std::string("Lulea HF"));
    CHECK_EQ(nhl94_world::transliterate_utf8("Zürich"), std::string("Zurich"));
    CHECK_EQ(nhl94_world::transliterate_utf8("HC Ambrì-Piotta"), std::string("HC Ambri-Piotta"));

    // Latin-1 Supplement and Latin Extended-A used by Core 7 languages.
    const std::uint32_t covered[] = {0x00C4, 0x00D6, 0x00C5, 0x00C9, 0x00DC, 0x00C8, 0x0160,
                                     0x010C, 0x0147, 0x0158, 0x011A, 0x0164, 0x010E, 0x016E,
                                     0x013D, 0x0139, 0x0150, 0x0170, 0x0100, 0x0112, 0x0122,
                                     0x0136, 0x013B, 0x0145, 0x016A, 0x011E, 0x015E, 0x0130};
    for (std::uint32_t cp : covered) {
        CHECK(nhl94_world::picker_has_glyph(cp));
        CHECK(!nhl94_world::transliterate_codepoint(cp).empty());
    }

    const std::vector<std::uint32_t> drawn_koln = nhl94_world::picker_draw_codepoints(koln);
    CHECK(contains_cp(drawn_koln, 0x00D6u));
    CHECK(!contains_cp(drawn_koln, static_cast<std::uint32_t>('?')));

    const std::vector<std::uint32_t> drawn_plzen = nhl94_world::picker_draw_codepoints(plzen);
    CHECK(contains_cp(drawn_plzen, 0x0160u));
    CHECK(contains_cp(drawn_plzen, 0x0147u));
    CHECK(!contains_cp(drawn_plzen, static_cast<std::uint32_t>('?')));

    // Every Latin-1 Supplement and Latin Extended-A letter draws without '?'.
    for (std::uint32_t cp = 0x00C0; cp <= 0x017F; ++cp) {
        if (cp == 0x00D7 || cp == 0x00F7) {
            continue;
        }
        std::string one;
        if (cp < 0x800) {
            one.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            one.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
        const std::vector<std::uint32_t> drawn = nhl94_world::picker_draw_codepoints(one);
        CHECK(!drawn.empty());
        CHECK(!contains_cp(drawn, static_cast<std::uint32_t>('?')));
    }

    // Missing glyph falls back to ASCII, not '?'. U+018F is outside the picker font.
    const std::string schwa = "\xC6\x8F";
    CHECK_EQ(nhl94_world::utf8_codepoints(schwa).front(), 0x018Fu);
    CHECK(!nhl94_world::picker_has_glyph(0x018F));
    const std::vector<std::uint32_t> drawn_schwa = nhl94_world::picker_draw_codepoints(schwa);
    CHECK(!contains_cp(drawn_schwa, static_cast<std::uint32_t>('?')));

    std::string bad = "A";
    bad.push_back(static_cast<char>(0xC3));
    bad.push_back('B');
    const std::vector<std::uint32_t> bad_cp = nhl94_world::utf8_codepoints(bad);
    CHECK_EQ(bad_cp.size(), static_cast<std::size_t>(3));
    CHECK_EQ(bad_cp[0], static_cast<std::uint32_t>('A'));
    CHECK_EQ(bad_cp[1], 0xFFFDu);
    CHECK_EQ(bad_cp[2], static_cast<std::uint32_t>('B'));
    CHECK_EQ(nhl94_world::transliterate_utf8(bad), std::string("AB"));

    check_loaded_name(NHL94_WORLD_DEL_JSON, "Kölner Haie", "Kolner Haie", 0x00F6u);
    check_loaded_name(NHL94_WORLD_DEL_JSON, "Eisbären Berlin", "Eisbaren Berlin", 0x00E4u);
    check_loaded_name(NHL94_WORLD_EXTRALIGA_JSON, "HC Škoda Plzeň", "HC Skoda Plzen", 0x0160u);
    check_loaded_name(NHL94_WORLD_EXTRALIGA_JSON, "Banes Motor České Budějovice",
                      "Banes Motor Ceske Budejovice", 0x010Cu);
    check_loaded_name(NHL94_WORLD_NL_JSON, "SC Bern", "SC Bern", static_cast<std::uint32_t>('B'));
    check_loaded_name(NHL94_WORLD_NL_JSON, "Genève-Servette HC", "Geneve-Servette HC", 0x00E8u);
    check_loaded_name(NHL94_WORLD_NL_JSON, "HC Fribourg-Gottéron", "HC Fribourg-Gotteron",
                      0x00E9u);
    check_loaded_name(NHL94_WORLD_LIIGA_JSON, "Ässät", "Assat", 0x00C4u);
    check_loaded_name(NHL94_WORLD_LIIGA_JSON, "Kärpät", "Karpat", 0x00E4u);
    check_loaded_name(NHL94_WORLD_SHL_JSON, "Brynäs IF", "Brynas IF", 0x00E4u);
    check_loaded_name(NHL94_WORLD_SHL_JSON, "Luleå HF", "Lulea HF", 0x00E5u);
    check_loaded_name(NHL94_WORLD_SHL_JSON, "Örebro HK", "Orebro HK", 0x00D6u);
}
