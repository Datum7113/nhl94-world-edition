#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>

inline int g_tests_failed = 0;
inline int g_tests_run = 0;

#define CHECK(cond)                                                                            \
    do {                                                                                       \
        ++g_tests_run;                                                                         \
        if (!(cond)) {                                                                         \
            ++g_tests_failed;                                                                  \
            std::fprintf(stderr, "CHECK failed: %s (%s:%d)\n", #cond, __FILE__, __LINE__);     \
        }                                                                                      \
    } while (0)

#define CHECK_EQ(a, b)                                                                         \
    do {                                                                                       \
        ++g_tests_run;                                                                         \
        const auto _va = (a);                                                                  \
        const auto _vb = (b);                                                                  \
        if (!(_va == _vb)) {                                                                   \
            ++g_tests_failed;                                                                  \
            std::fprintf(stderr, "CHECK_EQ failed: %s == %s (%s:%d)\n", #a, #b, __FILE__,      \
                         __LINE__);                                                            \
        }                                                                                      \
    } while (0)

void test_color_and_crc();
void test_world_loader();
void test_inject_and_roundtrip();
void test_promotion();
void test_rating_calibration();
void test_nhl_2025_26_import();
void test_shl_2025_26_import();
void test_nl_2025_26_import();
void test_liiga_2025_26_import();
void test_del_2025_26_import();
void test_extraliga_2025_26_import();
void test_khl_2025_26_import();
void test_match_setup();
void test_main_menu();
void test_bugfix();
void test_utf8_text();
void test_season();
