#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* C-callable bridge used by NHL94Recomp's game/nhl94_spec.c hooks.
 * The native C++ world database stays behind this API. */

int nhl94_world_load_json(const char* path, char* err, int err_len);

/* RatingScaleMode: 0 = WorldAbsolute, 1 = LeagueRelative (Arcade).
 * Setting the mode remaps any already-loaded stats-derived ratings. */
int nhl94_world_set_rating_scale_mode(int mode, char* err, int err_len);
int nhl94_world_rating_scale_mode(void);

int nhl94_world_inject_match(uint8_t* rom, size_t rom_size,
                             const char* home_team_id, const char* away_team_id,
                             int home_slot, int away_slot,
                             uint32_t scratch_offset,
                             uint32_t* home_block_addr, uint32_t* away_block_addr,
                             char* err, int err_len);

int nhl94_world_apply_wram(uint8_t* wram, size_t wram_size,
                           int home_slot, int away_slot,
                           uint32_t home_block_addr, uint32_t away_block_addr,
                           char* err, int err_len);

uint16_t nhl94_world_rgb_to_cram(uint8_t r, uint8_t g, uint8_t b);

int nhl94_world_rom_identity_ok(const uint8_t* rom, size_t rom_size);

/* Match selection used by the NHL94Recomp hook.
 * Flags: --home-league --home --away-league --away --rating-mode --data-dir
 *        --home-slot --away-slot --world-off --world-edition on|off
 * Returns 1 when the flag was consumed. CLI values override world_edition.ini. */
int nhl94_world_apply_selection_arg(const char* key, const char* val);
int nhl94_world_load_selection_ini(const char* path, char* err, int err_len);
void nhl94_world_set_selection_data_dir(const char* path);
/* 1 when the selected match should be injected. CLI --world-off wins over
 * world_edition.ini. Call after the ini file has been loaded. */
int nhl94_world_selection_enabled(void);
/* 1 when --home and --away were both passed. Those runs skip the picker. */
int nhl94_world_clubs_locked_by_cli(void);
/* 1 unless --no-picker was passed. */
int nhl94_world_picker_enabled(void);
/* 1 when --classic-menus was passed. Restores the EA logo, title, and 1994 setup. */
int nhl94_world_classic_menus(void);
/* 1 when --quick-start or --no-picker was passed. Skips the World Edition menu. */
int nhl94_world_quick_start(void);
/* 1 when Classic Quirks is On (original 1994 gameplay). Default 0, fixed. */
int nhl94_world_classic_quirks(void);
void nhl94_world_set_classic_quirks(int on);
int nhl94_world_save_selection_ini(const char* path, char* err, int err_len);
/* Copy the resolved menu options. Any pointer may be null. */
void nhl94_world_menu_options(int* play_mode, int* players, int* period_length, int* goalies,
                              int* user_records, int* penalties, int* line_changes);
int nhl94_world_apply_menu_options(int play_mode, int players, int period_length, int goalies,
                                   int user_records, int penalties, int line_changes);
const char* nhl94_world_selection_data_dir(void);
/* Load the Core 7 directory for the picker. Uses the resolved data dir. */
int nhl94_world_prepare_picker(char* err, int err_len);
int nhl94_world_picker_league_count(void);
const char* nhl94_world_picker_league_id(int index);
const char* nhl94_world_picker_league_name(int index);
int nhl94_world_picker_club_count(int league_index);
const char* nhl94_world_picker_club_abbrev(int league_index, int club_index);
const char* nhl94_world_picker_club_label(int league_index, int club_index);
const char* nhl94_world_picker_league_short(int index);
const char* nhl94_world_picker_club_city(int league_index, int club_index);
const char* nhl94_world_picker_club_name(int league_index, int club_index);
/* Writes home colour, then the badge border colour (accent, else away). */
int nhl94_world_picker_club_badge(int league_index, int club_index, unsigned char fill_rgb[3],
                                  unsigned char border_rgb[3]);
/* Current resolved selection, after ini and CLI. Buffers may be null. */
void nhl94_world_picker_current(char* home_league, int home_league_len, char* home, int home_len,
                                char* away_league, int away_league_len, char* away, int away_len,
                                char* rating_mode, int rating_mode_len);
/* Store the picker's choices. They override the ini file the same way CLI does. */
int nhl94_world_apply_picked_match(const char* home_league, const char* home,
                                   const char* away_league, const char* away,
                                   const char* rating_mode, char* err, int err_len);
int nhl94_world_inject_selected(uint8_t* rom, size_t rom_size,
                                uint32_t* home_block_addr, uint32_t* away_block_addr,
                                int* home_players, int* away_players,
                                char* err, int err_len);
const char* nhl94_world_selection_summary(void);

#ifdef __cplusplus
}
#endif
