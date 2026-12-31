/* nhl94_spec.c is compiled as C and calls these hooks. Referencing them from C
 * fails the MSVC link if the C++ definitions lose extern "C". */
#include <stdio.h>

int nhl94_world_recomp_handle_arg(const char* key, const char* val);
void nhl94_world_recomp_on_post_reset(void);
int nhl94_world_instruction_hook(unsigned pc);
int nhl94_world_run_team_picker(void);
int nhl94_world_run_main_menu(void);
void nhl94_world_set_game_windows_visible(int visible);
void nhl94_world_apply_rink_art(void);

/* The real menu is linked only into NHL94Recomp. This check covers the hook. */
int nhl94_world_run_team_picker(void) {
    return 1;
}
int nhl94_world_run_main_menu(void) {
    return 1;
}
int nhl94_world_run_season(int continue_existing) {
    (void)continue_existing;
    return 0;
}
int nhl94_world_season_save_exists(void) {
    return 0;
}
const char* nhl94_world_season_save_path(void) {
    return "season.json";
}
void nhl94_world_set_game_windows_visible(int visible) {
    (void)visible;
}
void nhl94_world_apply_rink_art(void) {}

int main(void) {
    int (*handle_arg)(const char*, const char*) = nhl94_world_recomp_handle_arg;
    void (*on_post_reset)(void) = nhl94_world_recomp_on_post_reset;
    int (*instruction_hook)(unsigned) = (int (*)(unsigned))nhl94_world_instruction_hook;
    if (!handle_arg || !on_post_reset || !instruction_hook) {
        fprintf(stderr, "world hook symbols were not linked\n");
        return 1;
    }
    if (handle_arg("--not-a-world-flag", "x") != 0) {
        fprintf(stderr, "unexpected world flag was consumed\n");
        return 1;
    }
    return 0;
}
