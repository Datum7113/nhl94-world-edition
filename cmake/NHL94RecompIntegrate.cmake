# NHL94Recomp match-engine integration.
#
# Core tests never fetch the engine and never need NHL94.bin.
# -DNHL94_WORLD_EDITION=ON plus -DNHL94_ROM_PATH=<dump> fetches the pinned
# upstream tree into the build directory, applies patches/nhl94_world_edition.patch,
# and builds NHL94Recomp. The ROM and generated C stay in the build tree.

option(NHL94_WORLD_EDITION "Fetch NHL94Recomp and hook the world-league injector" OFF)

set(NHL94_RECOMP_GIT_REPOSITORY "https://github.com/Mhopkinsinc/NHL94Recomp.git"
    CACHE STRING "Upstream NHL94Recomp repository")
set(NHL94_RECOMP_GIT_TAG "8bab2505b2de77c140ceacdab887eddeb31468c8"
    CACHE STRING "Pinned NHL94Recomp commit")

set(NHL94_WORLD_HAVE_RECOMP OFF)
set(NHL94_WORLD_HAVE_ROM OFF)
if(NHL94_ROM_PATH AND EXISTS "${NHL94_ROM_PATH}")
    set(NHL94_WORLD_HAVE_ROM ON)
endif()

if(NOT NHL94_WORLD_EDITION)
    message(STATUS "NHL94_WORLD_EDITION is OFF; match-engine target disabled.")
    return()
endif()

if(NOT NHL94_WORLD_HAVE_ROM)
    message(FATAL_ERROR
        "NHL94_WORLD_EDITION=ON requires NHL94_ROM_PATH to point at your legal "
        "USA/EU NHL94.bin (1,048,576 bytes, CRC32 9438F5DD).")
endif()

set(_nhl94_recomp_src "${CMAKE_BINARY_DIR}/nhl94recomp-src")
set(_nhl94_patch "${CMAKE_CURRENT_SOURCE_DIR}/patches/nhl94_world_edition.patch")
set(_nhl94_patch_stamp "${_nhl94_recomp_src}/.nhl94_world_edition_patched")

if(NHL94_RECOMP_ROOT AND EXISTS "${NHL94_RECOMP_ROOT}/CMakeLists.txt")
    message(STATUS "Copying NHL94Recomp checkout into the build tree: ${NHL94_RECOMP_ROOT}")
    file(COPY "${NHL94_RECOMP_ROOT}/" DESTINATION "${_nhl94_recomp_src}"
         PATTERN ".git" EXCLUDE
         PATTERN "build" EXCLUDE
         PATTERN "generated" EXCLUDE
         PATTERN "*.bin" EXCLUDE)
else()
    if(NOT EXISTS "${_nhl94_recomp_src}/CMakeLists.txt")
        message(STATUS "Fetching NHL94Recomp ${NHL94_RECOMP_GIT_TAG}")
        find_package(Git REQUIRED)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" clone --recursive "${NHL94_RECOMP_GIT_REPOSITORY}"
                    "${_nhl94_recomp_src}"
            RESULT_VARIABLE _nhl94_clone_rc
        )
        if(NOT _nhl94_clone_rc EQUAL 0)
            message(FATAL_ERROR "Could not clone ${NHL94_RECOMP_GIT_REPOSITORY}")
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${_nhl94_recomp_src}" checkout --detach
                    "${NHL94_RECOMP_GIT_TAG}"
            RESULT_VARIABLE _nhl94_checkout_rc
        )
        if(NOT _nhl94_checkout_rc EQUAL 0)
            message(FATAL_ERROR "Could not check out NHL94Recomp ${NHL94_RECOMP_GIT_TAG}")
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${_nhl94_recomp_src}" submodule update --init --recursive
            RESULT_VARIABLE _nhl94_sub_rc
        )
        if(NOT _nhl94_sub_rc EQUAL 0)
            message(FATAL_ERROR "Could not initialize NHL94Recomp submodules")
        endif()
    endif()
endif()

file(SHA256 "${_nhl94_patch}" _nhl94_patch_hash)
set(_nhl94_patch_stamp_text "")
if(EXISTS "${_nhl94_patch_stamp}")
    file(READ "${_nhl94_patch_stamp}" _nhl94_patch_stamp_text)
endif()
if(NOT _nhl94_patch_stamp_text STREQUAL "${_nhl94_patch_hash}\n")
    find_package(Git REQUIRED)
    # A previous patch may already be in this build-tree checkout. Restore the
    # two hooked files, then apply the current patch.
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -C "${_nhl94_recomp_src}" checkout -- game/nhl94_spec.c game/game.toml
        RESULT_VARIABLE _nhl94_restore_spec
    )
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -C "${_nhl94_recomp_src}/segagenesisrecomp" checkout -- runner/main.c
        RESULT_VARIABLE _nhl94_restore_main
    )
    if(NOT _nhl94_restore_spec EQUAL 0 OR NOT _nhl94_restore_main EQUAL 0)
        message(FATAL_ERROR "Could not restore NHL94Recomp files before reapplying the world-edition patch")
    endif()
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" apply --whitespace=nowarn "${_nhl94_patch}"
        WORKING_DIRECTORY "${_nhl94_recomp_src}"
        RESULT_VARIABLE _nhl94_patch_rc
        ERROR_VARIABLE _nhl94_patch_err
    )
    if(NOT _nhl94_patch_rc EQUAL 0)
        message(FATAL_ERROR "NHL94Recomp world-edition patch failed:\n${_nhl94_patch_err}")
    endif()
    file(WRITE "${_nhl94_patch_stamp}" "${_nhl94_patch_hash}\n")
endif()

# Stage the user dump only inside the build-tree checkout. Upstream gitignores *.bin.
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${NHL94_ROM_PATH}" "${_nhl94_recomp_src}/game/NHL94.bin"
)

set(NHL94_WORLD_HAVE_RECOMP ON)
add_subdirectory("${_nhl94_recomp_src}" "${CMAKE_BINARY_DIR}/nhl94recomp-build")

target_sources(NHL94Recomp PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/nhl94_recomp_hook.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/nhl94_bugfix_hook.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/nhl94_rink_art.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/team_picker.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/main_menu_ui.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/season_ui.cpp"
)
target_include_directories(NHL94Recomp PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${_nhl94_recomp_src}/segagenesisrecomp/runner/include"
    "${_nhl94_recomp_src}/segagenesisrecomp/runner/video"
    "${_nhl94_recomp_src}/segagenesisrecomp/runner/external/superzazu"
)
target_compile_definitions(NHL94Recomp PRIVATE
    NHL94_WORLD_EDITION=1
    NHL94_WORLD_LEAGUE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/leagues"
)
target_link_libraries(NHL94Recomp PRIVATE nhl94_world)

# NHL94Recomp is created in the fetched subdirectory, so the copy step is a
# parent-directory target that runs after the executable is linked.
add_custom_target(nhl94_world_runtime_files ALL
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:NHL94Recomp>/data"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/data/leagues"
        "$<TARGET_FILE_DIR:NHL94Recomp>/data/leagues"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:NHL94Recomp>/data/logos"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/data/logos"
        "$<TARGET_FILE_DIR:NHL94Recomp>/data/logos"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/world_edition.ini"
        "$<TARGET_FILE_DIR:NHL94Recomp>/world_edition.ini"
    COMMENT "Copying world-league JSON and world_edition.ini next to NHL94Recomp"
    VERBATIM
)
add_dependencies(nhl94_world_runtime_files NHL94Recomp)

message(STATUS "NHL94Recomp world edition target is available.")
