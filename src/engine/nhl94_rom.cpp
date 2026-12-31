#include "nhl94_world/nhl94_rom.hpp"

#include "nhl94_world/genesis_color.hpp"
#include "nhl94_world/nhl94_attrs.hpp"
#include "nhl94_world/rom_crc.hpp"

#include <algorithm>
#include <cstring>
#include <unordered_set>

namespace nhl94_world {
namespace {

void write_be16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value >> 8));
    out.push_back(static_cast<std::uint8_t>(value & 0xFFu));
}

void write_be16_at(std::vector<std::uint8_t>& out, std::size_t offset, std::uint16_t value) {
    out[offset] = static_cast<std::uint8_t>(value >> 8);
    out[offset + 1] = static_cast<std::uint8_t>(value & 0xFFu);
}

std::uint16_t read_be16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>((p[0] << 8) | p[1]);
}

std::uint32_t read_be32(const std::uint8_t* p) {
    return (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16) |
           (static_cast<std::uint32_t>(p[2]) << 8) | static_cast<std::uint32_t>(p[3]);
}

void write_be32_at(std::uint8_t* p, std::uint32_t value) {
    p[0] = static_cast<std::uint8_t>(value >> 24);
    p[1] = static_cast<std::uint8_t>(value >> 16);
    p[2] = static_cast<std::uint8_t>(value >> 8);
    p[3] = static_cast<std::uint8_t>(value);
}

// Live dump CRC32 9438F5DD: length word counts itself. Even-length names have
// no pad byte; odd-length names get one trailing 0 so the record stays even.
std::vector<std::uint8_t> encode_length_prefixed(const std::string& text) {
    std::size_t padded = text.size();
    if (padded & 1u) {
        ++padded;
    }
    const std::uint16_t length = static_cast<std::uint16_t>(2 + padded);
    std::vector<std::uint8_t> out;
    write_be16(out, length);
    out.insert(out.end(), text.begin(), text.end());
    out.resize(static_cast<std::size_t>(length), 0);
    return out;
}

bool decode_length_prefixed(const std::uint8_t* rom, std::size_t rom_size, std::size_t& cursor,
                            std::string& out, std::string& error) {
    if (cursor + 2 > rom_size) {
        error = "truncated length-prefixed string";
        return false;
    }
    const std::uint16_t length = read_be16(rom + cursor);
    if (length < 2 || cursor + length > rom_size) {
        error = "invalid length-prefixed string";
        return false;
    }
    const char* begin = reinterpret_cast<const char*>(rom + cursor + 2);
    const char* end = begin + (length - 2);
    while (end > begin && end[-1] == '\0') {
        --end;
    }
    out.assign(begin, end);
    cursor += length;
    return true;
}

void append_bytes(std::vector<std::uint8_t>& dest, const std::vector<std::uint8_t>& src) {
    dest.insert(dest.end(), src.begin(), src.end());
}

int games_played(const Player& player) {
    return player.stats ? player.stats->games_played : 0;
}

int points(const Player& player) {
    return player.stats ? player.stats->points : 0;
}

bool better_goalie(const Player& a, const Player& b) {
    if (games_played(a) != games_played(b)) {
        return games_played(a) > games_played(b);
    }
    const double as = a.stats ? a.stats->save_pct : 0.0;
    const double bs = b.stats ? b.stats->save_pct : 0.0;
    if (as != bs) {
        return as > bs;
    }
    return a.full_name < b.full_name;
}

bool better_skater(const Player& a, const Player& b) {
    if (games_played(a) != games_played(b)) {
        return games_played(a) > games_played(b);
    }
    if (points(a) != points(b)) {
        return points(a) > points(b);
    }
    return a.full_name < b.full_name;
}

std::vector<Player> ordered_roster(const Team& team) {
    return select_match_roster(team);
}

bool same_rgb(Rgb888 a, Rgb888 b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

Rgb888 resolved_pants(const Team& team) {
    return team.has_pants_color ? team.pants_color : team.home_color;
}

// Stripe colour. Prefer the club accent when it is not the jersey colour,
// otherwise the other of the home/away pair so the stripe still reads.
Rgb888 trim_color(const Team& team, Rgb888 jersey) {
    if (team.has_accent_color && !same_rgb(team.accent_color, jersey)) {
        return team.accent_color;
    }
    if (!same_rgb(team.away_color, jersey)) {
        return team.away_color;
    }
    return team.home_color;
}

void fill_palette_line(std::uint16_t line[16], Rgb888 jersey, Rgb888 pants, Rgb888 trim,
                       Rgb888 socks) {
    const Rgb888 pants_light = shade_rgb(pants, 1);
    const Rgb888 pants_dark = shade_rgb(pants, -1);
    const Rgb888 trim_light = shade_rgb(trim, 1);
    const Rgb888 jersey_light = shade_rgb(jersey, 2);
    const Rgb888 jersey_dark = shade_rgb(jersey, -2);

    // CRAM line map from CRC32 9438F5DD. Calgary's home line and the nhl94.com
    // ice-logo palette test agree on the roles:
    //   3-5 pants fade, 8 pants stripe / elbow trim, 9 shoulder trim / waist /
    //   top sock stripe, 10 shoulder / elbow / sock, 11-13 jersey and helmet.
    // The centre-ice logo is drawn from this same line, so these entries also
    // recolour the 1994 logo. Shared entries stay at the original constants so
    // ice, skin, stick, and shadow pixels keep their contrast.
    line[0] = kCramIce;
    line[1] = kCramDarkGrey;
    line[2] = kCramBlack;
    line[3] = rgb888_to_genesis_cram(pants);
    line[4] = rgb888_to_genesis_cram(pants_light);
    line[5] = rgb888_to_genesis_cram(pants_dark);
    line[6] = kCramSkin;
    line[7] = kCramSkinShadow;
    line[8] = rgb888_to_genesis_cram(trim);
    line[9] = rgb888_to_genesis_cram(trim_light);
    line[10] = rgb888_to_genesis_cram(socks);
    line[11] = rgb888_to_genesis_cram(jersey);
    line[12] = rgb888_to_genesis_cram(jersey_light);
    line[13] = rgb888_to_genesis_cram(jersey_dark);
    line[14] = kCramShared14;
    line[15] = kCramShared15;
}

int pick_index(const std::vector<Player>& roster, Position position, int fallback,
               const int* used, int used_count) {
    for (std::size_t i = 0; i < roster.size(); ++i) {
        if (roster[i].position != position) {
            continue;
        }
        bool taken = false;
        for (int u = 0; u < used_count; ++u) {
            if (used[u] == static_cast<int>(i)) {
                taken = true;
                break;
            }
        }
        if (!taken) {
            return static_cast<int>(i);
        }
    }
    return fallback;
}

int first_skater(const std::vector<Player>& roster, int fallback) {
    for (std::size_t i = 0; i < roster.size(); ++i) {
        if (!is_goalie(roster[i])) {
            return static_cast<int>(i);
        }
    }
    return fallback;
}

void write_line_record(std::vector<std::uint8_t>& out, const int indexes[6]) {
    out.push_back(0x01);
    for (int i = 0; i < 6; ++i) {
        out.push_back(static_cast<std::uint8_t>(indexes[i]));
    }
    out.push_back(0x00);
}

bool measure_team_block_size(const std::uint8_t* rom, std::size_t rom_size, std::uint32_t block_addr,
                             std::uint32_t& size_out) {
    if (block_addr + 12 > rom_size) {
        return false;
    }
    const std::uint8_t* block = rom + block_addr;
    const std::uint16_t player_off = read_be16(block + 0);
    const std::uint16_t palette_off = read_be16(block + 2);
    const std::uint16_t names_off = read_be16(block + 4);
    const std::uint16_t lineup_off = read_be16(block + 6);
    const std::uint16_t roster_info_off = read_be16(block + 8);
    const std::uint16_t attr_off = read_be16(block + 10);
    if (palette_off != 0x000C || roster_info_off != 0x004C || attr_off != 0x0050 ||
        lineup_off != 0x0052 || player_off != 0x0092) {
        return false;
    }
    std::size_t cursor = block_addr + names_off;
    for (int i = 0; i < 4; ++i) {
        if (cursor + 2 > rom_size) {
            return false;
        }
        const std::uint16_t length = read_be16(rom + cursor);
        if (length < 2 || cursor + length > rom_size) {
            return false;
        }
        cursor += length;
    }
    if (cursor < block_addr) {
        return false;
    }
    size_out = static_cast<std::uint32_t>(cursor - block_addr);
    return size_out >= 0x92;
}

}  // namespace

std::string ascii_fold_rom_name(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(c));
            ++i;
            continue;
        }
        const std::string rest = text.substr(i);
        bool matched = false;
        static const struct {
            const char* utf8;
            const char* ascii;
        } kMap[] = {
            {"á", "a"}, {"à", "a"}, {"ä", "a"}, {"â", "a"}, {"å", "a"}, {"ã", "a"},
            {"é", "e"}, {"è", "e"}, {"ë", "e"}, {"ê", "e"}, {"ě", "e"},
            {"í", "i"}, {"ì", "i"}, {"ï", "i"}, {"î", "i"},
            {"ó", "o"}, {"ò", "o"}, {"ö", "o"}, {"ô", "o"}, {"ø", "o"}, {"õ", "o"},
            {"ú", "u"}, {"ù", "u"}, {"ü", "u"}, {"û", "u"}, {"ů", "u"},
            {"ý", "y"}, {"ÿ", "y"}, {"ñ", "n"}, {"ň", "n"}, {"ç", "c"}, {"č", "c"},
            {"ć", "c"}, {"š", "s"}, {"ś", "s"}, {"ž", "z"}, {"ź", "z"}, {"ż", "z"},
            {"ř", "r"}, {"ť", "t"}, {"ď", "d"}, {"ľ", "l"}, {"ĺ", "l"},
            {"Á", "A"}, {"Ä", "A"}, {"Å", "A"}, {"É", "E"}, {"Ö", "O"}, {"Ü", "U"},
            {"Ø", "O"}, {"Ě", "E"}, {"ě", "e"},
        };
        for (const auto& entry : kMap) {
            const std::size_t n = std::strlen(entry.utf8);
            if (rest.compare(0, n, entry.utf8) == 0) {
                out.append(entry.ascii);
                i += n;
                matched = true;
                break;
            }
        }
        if (!matched) {
            ++i;
        }
    }
    if (static_cast<int>(out.size()) > kNhl94MaxRomName) {
        out.resize(static_cast<std::size_t>(kNhl94MaxRomName));
    }
    return out;
}

std::vector<Player> select_match_roster(const Team& team) {
    std::vector<Player> goalies;
    std::vector<Player> skaters;
    for (const Player& player : team.players) {
        if (is_goalie(player)) {
            goalies.push_back(player);
        } else {
            skaters.push_back(player);
        }
    }
    std::sort(goalies.begin(), goalies.end(), better_goalie);
    std::sort(skaters.begin(), skaters.end(), better_skater);

    std::vector<Player> selected;
    std::unordered_set<int> jerseys;
    auto take = [&](const Player& player) {
        if (static_cast<int>(selected.size()) >= kNhl94MaxRoster) {
            return;
        }
        if (!jerseys.insert(player.jersey_number).second) {
            return;
        }
        selected.push_back(player);
    };
    int goalie_count = 0;
    for (const Player& goalie : goalies) {
        if (goalie_count >= kNhl94MaxGoalies) {
            break;
        }
        const std::size_t before = selected.size();
        take(goalie);
        if (selected.size() > before) {
            ++goalie_count;
        }
    }
    for (const Player& skater : skaters) {
        take(skater);
    }
    return selected;
}

EncodedTeamBlock encode_team_block(const Team& team) {
    EncodedTeamBlock encoded;
    const std::vector<Player> roster = ordered_roster(team);
    const int goalie_count = static_cast<int>(
        std::count_if(roster.begin(), roster.end(), [](const Player& p) { return is_goalie(p); }));

    encoded.bytes.assign(12, 0);  // six header offset words

    encoded.palette_off = static_cast<std::uint16_t>(encoded.bytes.size());
    std::uint16_t home_line[16];
    std::uint16_t away_line[16];
    // SetTeamColors loads the home club's first line and the away club's
    // second line. Pants stay the club pants colour on both lines.
    const Rgb888 pants = resolved_pants(team);
    fill_palette_line(home_line, team.home_color, pants, trim_color(team, team.home_color), pants);
    fill_palette_line(away_line, team.away_color, pants, trim_color(team, team.away_color), pants);
    for (int i = 0; i < 16; ++i) {
        write_be16(encoded.bytes, home_line[i]);
    }
    for (int i = 0; i < 16; ++i) {
        write_be16(encoded.bytes, away_line[i]);
    }

    encoded.roster_info_off = static_cast<std::uint16_t>(encoded.bytes.size());
    encoded.bytes.insert(encoded.bytes.end(), 4, 0);
    encoded.attr_count_off = static_cast<std::uint16_t>(encoded.bytes.size());
    write_be16(encoded.bytes, encode_goalie_count_word(goalie_count));

    encoded.lineup_off = static_cast<std::uint16_t>(encoded.bytes.size());
    const int fallback = first_skater(roster, 0);
    int start[6];
    start[0] = pick_index(roster, Position::LD, fallback, start, 0);
    start[1] = pick_index(roster, Position::RD, start[0], start, 1);
    start[2] = pick_index(roster, Position::LW, fallback, start, 2);
    start[3] = pick_index(roster, Position::C, fallback, start, 3);
    start[4] = pick_index(roster, Position::RW, fallback, start, 4);
    start[5] = pick_index(roster, Position::C, fallback, start, 5);
    if (start[5] == start[3]) {
        start[5] = pick_index(roster, Position::LW, start[2], start, 5);
    }
    for (int line = 0; line < 8; ++line) {
        write_line_record(encoded.bytes, start);
    }

    encoded.player_list_off = static_cast<std::uint16_t>(encoded.bytes.size());
    for (const Player& player : roster) {
        append_bytes(encoded.bytes, encode_length_prefixed(ascii_fold_rom_name(player.full_name)));
        const PackedAttributes packed = pack_player_attributes(player);
        encoded.bytes.insert(encoded.bytes.end(), packed.bytes, packed.bytes + 8);
    }
    write_be16(encoded.bytes, 0x0002);  // terminator record

    encoded.names_off = static_cast<std::uint16_t>(encoded.bytes.size());
    append_bytes(encoded.bytes, encode_length_prefixed(ascii_fold_rom_name(team.city)));
    append_bytes(encoded.bytes, encode_length_prefixed(ascii_fold_rom_name(team.abbrev)));
    append_bytes(encoded.bytes, encode_length_prefixed(ascii_fold_rom_name(team.name)));
    append_bytes(encoded.bytes, encode_length_prefixed(ascii_fold_rom_name(team.arena)));

    write_be16_at(encoded.bytes, 0, encoded.player_list_off);
    write_be16_at(encoded.bytes, 2, encoded.palette_off);
    write_be16_at(encoded.bytes, 4, encoded.names_off);
    write_be16_at(encoded.bytes, 6, encoded.lineup_off);
    write_be16_at(encoded.bytes, 8, encoded.roster_info_off);
    write_be16_at(encoded.bytes, 10, encoded.attr_count_off);
    return encoded;
}

bool decode_team_block(const std::uint8_t* rom, std::size_t rom_size, std::uint32_t block_addr,
                       DecodedTeam& out, std::string& error) {
    if (block_addr + 12 > rom_size) {
        error = "team block header is outside the ROM image";
        return false;
    }
    const std::uint8_t* block = rom + block_addr;
    const std::uint16_t player_off = read_be16(block + 0);
    const std::uint16_t palette_off = read_be16(block + 2);
    const std::uint16_t names_off = read_be16(block + 4);
    const std::uint16_t attr_off = read_be16(block + 10);

    if (block_addr + palette_off + 64 > rom_size) {
        error = "palette block is outside the ROM image";
        return false;
    }
    const std::uint8_t* palette = block + palette_off;
    for (int i = 0; i < 16; ++i) {
        out.home_palette[i] = read_be16(palette + i * 2);
        out.away_palette[i] = read_be16(palette + 0x20 + i * 2);
    }

    int goalie_count = 1;
    if (block_addr + attr_off + 2 <= rom_size) {
        goalie_count = decode_goalie_count_word(read_be16(block + attr_off));
        if (goalie_count <= 0) {
            goalie_count = 1;
        }
        if (goalie_count > 4) {
            goalie_count = 4;
        }
    }

    std::size_t cursor = block_addr + player_off;
    out.players.clear();
    int index = 0;
    while (true) {
        if (cursor + 2 > rom_size) {
            error = "truncated player list";
            return false;
        }
        const std::uint16_t length = read_be16(rom + cursor);
        if (length == 2) {
            break;
        }
        Player player;
        if (!decode_length_prefixed(rom, rom_size, cursor, player.full_name, error)) {
            return false;
        }
        if (cursor + 8 > rom_size) {
            error = "truncated player attributes";
            return false;
        }
        PackedAttributes packed;
        std::memcpy(packed.bytes, rom + cursor, 8);
        cursor += 8;
        const bool goalie = index < goalie_count || rom_attributes_are_goalie(packed);
        unpack_player_attributes(packed, goalie, player);
        if (!goalie) {
            player.position = Position::C;
        }
        player.id = player.full_name;
        out.players.push_back(std::move(player));
        ++index;
        if (index > 26) {
            error = "player list exceeded 26 records";
            return false;
        }
    }

    cursor = block_addr + names_off;
    if (!decode_length_prefixed(rom, rom_size, cursor, out.city, error) ||
        !decode_length_prefixed(rom, rom_size, cursor, out.abbrev, error) ||
        !decode_length_prefixed(rom, rom_size, cursor, out.name, error) ||
        !decode_length_prefixed(rom, rom_size, cursor, out.arena, error)) {
        return false;
    }
    return true;
}

std::uint32_t read_team_pointer(const std::uint8_t* rom, int team_slot) {
    return read_be32(rom + kTeam0Pointer + static_cast<std::uint32_t>(team_slot) * 4u);
}

void write_team_pointer(std::uint8_t* rom, int team_slot, std::uint32_t block_addr) {
    write_be32_at(rom + kTeam0Pointer + static_cast<std::uint32_t>(team_slot) * 4u, block_addr);
}

bool has_menu_default_loader(const std::uint8_t* rom, std::size_t rom_size) {
    // $017C72: st $D064; lea $FFD048,a0; lea $17C8E,a1; moveq #8,d0
    static const std::uint8_t kLoader[] = {0x50, 0xF8, 0xD0, 0x64, 0x20, 0x7C, 0xFF, 0xFF,
                                           0xD0, 0x48, 0x22, 0x7C, 0x00, 0x01, 0x7C, 0x8E};
    if (!rom || rom_size < kMenuTeam2DefaultRom + 2u) {
        return false;
    }
    for (std::size_t i = 0; i < sizeof(kLoader); ++i) {
        if (rom[0x00017C72u + i] != kLoader[i]) {
            return false;
        }
    }
    return true;
}

bool apply_team_select_defaults(std::uint8_t* rom, std::size_t rom_size, int home_slot,
                                int away_slot, std::string& error) {
    if (!has_menu_default_loader(rom, rom_size)) {
        return true;
    }
    if (home_slot < 0 || home_slot >= kNhl94TeamSlots || away_slot < 0 ||
        away_slot >= kNhl94TeamSlots) {
        error = "team-select slot must be in 0..27";
        return false;
    }
    if (home_slot == away_slot) {
        error = "home and away slots must differ";
        return false;
    }
    // Team 1 is home and Team 2 is the visitor. The right banner is Team 1.
    rom[kMenuTeam1DefaultRom] = 0;
    rom[kMenuTeam1DefaultRom + 1] = static_cast<std::uint8_t>(home_slot);
    rom[kMenuTeam2DefaultRom] = 0;
    rom[kMenuTeam2DefaultRom + 1] = static_cast<std::uint8_t>(away_slot);
    return true;
}

bool apply_menu_option_defaults(std::uint8_t* rom, std::size_t rom_size, int play_mode, int players,
                                int period_length, int goalies, int user_records, int penalties,
                                int line_changes, std::string& error) {
    if (!has_menu_default_loader(rom, rom_size)) {
        return true;
    }
    if (rom_size < kMenuLineDefaultRom + 2u) {
        error = "ROM is too small for the setup-menu defaults";
        return false;
    }
    auto write_word = [&](std::uint32_t addr, int value) {
        rom[addr] = 0;
        rom[addr + 1] = static_cast<std::uint8_t>(value & 0xFF);
    };
    write_word(kMenuDefaultsRom, play_mode == 100 ? 0 : play_mode);
    write_word(kMenuDefaultsRom + 2u, players);
    write_word(kMenuPeriodDefaultRom, period_length);
    write_word(kMenuPeriodDefaultRom + 2u, goalies);
    write_word(kMenuPeriodDefaultRom + 4u, user_records);
    write_word(kMenuPeriodDefaultRom + 6u, penalties);
    write_word(kMenuLineDefaultRom, line_changes);
    error.clear();
    return true;
}

InjectResult inject_match_teams(std::uint8_t* rom, std::size_t rom_size, const Team& home,
                                const Team& away, int home_slot, int away_slot,
                                std::uint32_t scratch_offset) {
    InjectResult result;
    if (!rom || rom_size < kNhl94RomSize || rom_size > kExpandedRomSize) {
        result.error = "ROM image must be the 1 MB NHL '94 cartridge, optionally extended through $3FFFFF";
        return result;
    }
    if (home_slot < 0 || home_slot >= kNhl94TeamSlots || away_slot < 0 ||
        away_slot >= kNhl94TeamSlots) {
        result.error = "team slot must be in 0..27";
        return result;
    }
    if (home_slot == away_slot) {
        result.error = "home and away slots must be different";
        return result;
    }
    if (home.players.size() < 6 || away.players.size() < 6) {
        result.error = "each injected team needs at least 6 players";
        return result;
    }

    const EncodedTeamBlock home_block = encode_team_block(home);
    const EncodedTeamBlock away_block = encode_team_block(away);
    const std::uint32_t home_size = static_cast<std::uint32_t>(home_block.bytes.size());
    const std::uint32_t away_size = static_cast<std::uint32_t>(away_block.bytes.size());

    std::uint32_t home_addr = scratch_offset;
    std::uint32_t away_addr = scratch_offset + home_size;

    if (scratch_offset == 0) {
        const std::uint32_t home_orig = read_team_pointer(rom, home_slot);
        const std::uint32_t away_orig = read_team_pointer(rom, away_slot);
        std::uint32_t home_slot_size = 0;
        std::uint32_t away_slot_size = 0;
        const bool home_fits = measure_team_block_size(rom, rom_size, home_orig, home_slot_size) &&
                               home_size <= home_slot_size;
        const bool away_fits = measure_team_block_size(rom, rom_size, away_orig, away_slot_size) &&
                               away_size <= away_slot_size;
        if (home_fits && away_fits) {
            home_addr = home_orig;
            away_addr = away_orig;
        } else if (home_size + away_size <= kVerifiedFfTailSize &&
                   kVerifiedFfTailOffset + home_size + away_size <= kNhl94RomSize) {
            home_addr = kVerifiedFfTailOffset;
            away_addr = kVerifiedFfTailOffset + home_size;
        } else if (rom_size >= kExpandedRomBase + home_size + away_size) {
            home_addr = kExpandedRomBase;
            away_addr = kExpandedRomBase + home_size;
        } else {
            result.error = "encoded team blocks do not fit in the original slots, the FF tail, or the expanded ROM map";
            return result;
        }
    } else {
        const std::uint32_t end_addr = away_addr + away_size;
        if (scratch_offset < kNhl94RomSize && end_addr > kNhl94RomSize) {
            result.error = "encoded team blocks do not fit in the scratch region";
            return result;
        }
        if (end_addr > rom_size) {
            result.error = "encoded team blocks do not fit in the scratch region";
            return result;
        }
    }

    std::memcpy(rom + home_addr, home_block.bytes.data(), home_block.bytes.size());
    std::memcpy(rom + away_addr, away_block.bytes.data(), away_block.bytes.size());
    write_team_pointer(rom, home_slot, home_addr);
    write_team_pointer(rom, away_slot, away_addr);

    result.ok = true;
    result.home_block_addr = home_addr;
    result.away_block_addr = away_addr;
    return result;
}

bool apply_wram_match(std::uint8_t* wram, std::size_t wram_size, int home_slot, int away_slot,
                      std::uint32_t home_block_addr, std::uint32_t away_block_addr,
                      std::string& error) {
    if (!wram || wram_size < 0x10000u) {
        error = "WRAM buffer must be the 64 KB Genesis work RAM";
        return false;
    }
    auto write16 = [&](std::uint32_t addr, std::uint16_t value) {
        wram[addr] = static_cast<std::uint8_t>(value >> 8);
        wram[addr + 1] = static_cast<std::uint8_t>(value & 0xFFu);
    };
    auto write32 = [&](std::uint32_t addr, std::uint32_t value) {
        write_be32_at(wram + addr, value);
    };
    write16(kHomeTeamWram, static_cast<std::uint16_t>(home_slot));
    write16(kVisTeamWram, static_cast<std::uint16_t>(away_slot));
    write32(kHomeTeamRecord + kTeamRecordDataPtr, home_block_addr);
    write32(kAwayTeamRecord + kTeamRecordDataPtr, away_block_addr);
    write16(kHomeTeamRecord + 0x28u, static_cast<std::uint16_t>(home_slot));
    write16(kAwayTeamRecord + 0x28u, static_cast<std::uint16_t>(away_slot));
    return true;
}

std::uint16_t rom_header_checksum(const std::uint8_t* rom, std::size_t rom_size) {
    // The cartridge checksum covers the 1 MB image only. Bytes past $100000
    // are runtime expansion and are not part of the Genesis header sum.
    const std::size_t end = rom_size < kNhl94RomSize ? rom_size : kNhl94RomSize;
    std::uint32_t sum = 0;
    for (std::size_t offset = 0x200; offset + 1 < end; offset += 2) {
        sum += read_be16(rom + offset);
    }
    return static_cast<std::uint16_t>(sum & 0xFFFFu);
}

bool refresh_rom_header_checksum(std::uint8_t* rom, std::size_t rom_size, std::string& error) {
    if (!rom || rom_size < 0x200 || (rom_size % 2u) != 0) {
        error = "ROM image is too small for a Genesis header checksum";
        return false;
    }
    const std::uint16_t sum = rom_header_checksum(rom, rom_size);
    rom[0x18E] = static_cast<std::uint8_t>(sum >> 8);
    rom[0x18F] = static_cast<std::uint8_t>(sum & 0xFFu);
    error.clear();
    return true;
}

std::uint32_t nhl94_game_checksum(const std::uint8_t* rom, std::size_t rom_size) {
    constexpr std::uint32_t kLongs = 0x0003FEB0u;
    constexpr std::uint32_t kSkip = 0x0000018Cu;
    if (!rom || rom_size < 0x000FFAC0u) {
        return 0;
    }
    std::uint32_t sum = 0;
    std::uint32_t addr = 0;
    for (std::uint32_t i = 0; i < kLongs; ++i) {
        if (addr == kSkip) {
            addr += 4;
            continue;
        }
        sum += read_be32(rom + addr);
        addr += 4;
    }
    return sum;
}

bool repair_nhl94_game_checksum(std::uint8_t* rom, std::size_t rom_size, std::uint32_t expected,
                                std::string& error) {
    if (!rom || rom_size < kNhl94ChecksumPadOffset + 4u) {
        error = "ROM image is too small for the NHL '94 checksum pad";
        return false;
    }
    const std::uint32_t current = nhl94_game_checksum(rom, rom_size);
    const std::uint32_t pad = read_be32(rom + kNhl94ChecksumPadOffset);
    write_be32_at(rom + kNhl94ChecksumPadOffset, pad + (expected - current));
    if (nhl94_game_checksum(rom, rom_size) != expected) {
        error = "NHL '94 checksum repair did not restore the boot sum";
        return false;
    }
    error.clear();
    return true;
}

std::vector<std::uint8_t> make_synthetic_rom() {
    std::vector<std::uint8_t> rom(kNhl94RomSize, 0xFF);
    // Harmless placeholder blocks so unused slots still have in-range pointers.
    const std::uint32_t dummy = 0x00080000u;
    rom[dummy] = 0x00;
    rom[dummy + 1] = 0x0C;
    for (int slot = 0; slot < kNhl94TeamSlots; ++slot) {
        write_team_pointer(rom.data(), slot, dummy);
    }
    return rom;
}

}  // namespace nhl94_world
