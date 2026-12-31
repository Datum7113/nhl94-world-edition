#include "test_harness.hpp"

int main() {
    test_color_and_crc();
    test_world_loader();
    test_inject_and_roundtrip();
    test_promotion();
    test_rating_calibration();
    test_nhl_2025_26_import();
    test_shl_2025_26_import();
    test_nl_2025_26_import();
    test_liiga_2025_26_import();
    test_del_2025_26_import();
    test_extraliga_2025_26_import();
    test_khl_2025_26_import();
    test_match_setup();
    test_main_menu();
    test_bugfix();
    test_utf8_text();
    test_season();
    if (g_tests_failed) {
        std::fprintf(stderr, "%d / %d checks failed\n", g_tests_failed, g_tests_run);
        return 1;
    }
    std::printf("All %d checks passed\n", g_tests_run);
    return 0;
}
