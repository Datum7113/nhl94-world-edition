add_executable(nhl94_world_tests
    test_main.cpp
    test_color.cpp
    test_world.cpp
    test_inject.cpp
    test_promotion.cpp
    test_ratings.cpp
    test_nhl_import.cpp
    test_shl_import.cpp
    test_nl_import.cpp
    test_liiga_import.cpp
    test_del_import.cpp
    test_extraliga_import.cpp
    test_khl_import.cpp
    test_match_setup.cpp
    test_main_menu.cpp
    test_bugfix.cpp
    test_utf8_text.cpp
    test_season.cpp
)
target_link_libraries(nhl94_world_tests PRIVATE nhl94_world::nhl94_world)
target_include_directories(nhl94_world_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(nhl94_world_tests PRIVATE
    NHL94_WORLD_SAMPLE_JSON="${CMAKE_SOURCE_DIR}/data/sample/world_2025_26_sample.json"
    NHL94_WORLD_NHL_JSON="${CMAKE_SOURCE_DIR}/data/leagues/nhl_2025_26.json"
    NHL94_WORLD_SHL_JSON="${CMAKE_SOURCE_DIR}/data/leagues/shl_2025_26.json"
    NHL94_WORLD_NL_JSON="${CMAKE_SOURCE_DIR}/data/leagues/nl_2025_26.json"
    NHL94_WORLD_LIIGA_JSON="${CMAKE_SOURCE_DIR}/data/leagues/liiga_2025_26.json"
    NHL94_WORLD_DEL_JSON="${CMAKE_SOURCE_DIR}/data/leagues/del_2025_26.json"
    NHL94_WORLD_EXTRALIGA_JSON="${CMAKE_SOURCE_DIR}/data/leagues/extraliga_2025_26.json"
    NHL94_WORLD_KHL_JSON="${CMAKE_SOURCE_DIR}/data/leagues/khl_2025_26.json"
    NHL94_WORLD_LEAGUE_DIR="${CMAKE_SOURCE_DIR}/data/leagues"
)

if(MSVC)
    target_compile_options(nhl94_world_tests PRIVATE /W4 /utf-8)
else()
    target_compile_options(nhl94_world_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME nhl94_world_tests COMMAND nhl94_world_tests)

# Link the real recomp hook against C definitions of the runner symbols.
# On MSVC this fails if genesis_runtime.h is included with C++ linkage, or if
# the hook entry points are not extern "C". GCC does not mangle globals, so
# the check is decisive on the Visual Studio build the Windows build uses.
add_executable(nhl94_world_linkage_check
    recomp_linkage/upstream_symbols.c
    recomp_linkage/call_hooks.c
    ${CMAKE_SOURCE_DIR}/src/engine/nhl94_recomp_hook.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/nhl94_bugfix_hook.cpp
)
target_include_directories(nhl94_world_linkage_check PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/recomp_linkage
    ${CMAKE_SOURCE_DIR}/include
)
target_link_libraries(nhl94_world_linkage_check PRIVATE nhl94_world::nhl94_world)
if(MSVC)
    target_compile_options(nhl94_world_linkage_check PRIVATE /W4 /utf-8)
else()
    target_compile_options(nhl94_world_linkage_check PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME nhl94_world_linkage_check COMMAND nhl94_world_linkage_check)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME nhl94_world_recomp_boot
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_recomp_boot.py)
    set_tests_properties(nhl94_world_recomp_boot PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 180)
    add_test(NAME nhl94_world_recomp_team_select
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_recomp_team_select.py)
    set_tests_properties(nhl94_world_recomp_team_select PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 180)
    add_test(NAME nhl94_world_recomp_pregame
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_recomp_pregame.py)
    set_tests_properties(nhl94_world_recomp_pregame PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 180)
    add_test(NAME nhl94_world_recomp_bugfix
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_recomp_bugfix.py)
    set_tests_properties(nhl94_world_recomp_bugfix PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 180)
    add_test(NAME nhl94_world_recomp_rink_art
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_recomp_rink_art.py)
    set_tests_properties(nhl94_world_recomp_rink_art PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 180)
    if(NHL94_ROM_PATH)
        set_tests_properties(nhl94_world_recomp_boot nhl94_world_recomp_team_select
            nhl94_world_recomp_pregame nhl94_world_recomp_bugfix
            nhl94_world_recomp_rink_art PROPERTIES
            ENVIRONMENT "NHL94_ROM_PATH=${NHL94_ROM_PATH}")
    endif()
endif()
