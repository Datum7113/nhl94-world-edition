#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Hide the 1994 slot art after the game has drawn the current frame.
 * Applies only when World Edition clubs are injected and --classic-menus
 * is off. --world-off and --classic-menus leave the original art alone. */
void nhl94_world_apply_rink_art(void);

/* Future home-team center-ice logo. Looks for
 * data/logos/<league>/<ABBR>.png beside the league data.
 * Returns 1 when that logo was drawn into the center-ice tiles.
 * The current build never draws the PNG: a missing or present file
 * returns 0, and the caller paints plain ice. A later draw must write
 * the 24 logo tiles and point the center-ice nametable cells back at
 * those tiles before returning 1. */
int nhl94_world_try_draw_center_ice_logo(void);

/* Future pre-game banner. side 0 is the home club, side 1 is the away club.
 * Returns 1 when a later club-color or logo banner was drawn into that
 * club's 22 banner tiles. The current build returns 0, and the caller
 * paints a black banner with the city name in white. */
int nhl94_world_try_draw_pregame_banner(int side);

#ifdef __cplusplus
}
#endif
