cmake_minimum_required(VERSION 3.16)
project(nhl94_world_edition VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(NHL94_WORLD_BUILD_TESTS "Build the core unit-test suite" ON)

# Optional path to the user's legal USA/EU NHL94.bin dump. Never committed.
set(NHL94_ROM_PATH "" CACHE FILEPATH
    "Path to a user-supplied USA/EU NHL Hockey '94 dump (1 MB, CRC32 9438F5DD)")

# Optional local checkout of Mhopkinsinc/NHL94Recomp. When unset and
# NHL94_WORLD_EDITION=ON, CMake clones the pinned upstream commit into the build tree.
set(NHL94_RECOMP_ROOT "" CACHE PATH
    "Optional local NHL94Recomp checkout; otherwise the pinned upstream commit is fetched")

add_library(nhl94_world STATIC
    src/core/genesis_color.cpp
    src/core/rom_crc.cpp
    src/core/types.cpp
    src/core/rating_map.cpp
    src/core/utf8_text.cpp
    src/core/world_db.cpp
    src/core/promotion.cpp
    src/core/season.cpp
    src/engine/nhl94_attrs.cpp
    src/engine/nhl94_rom.cpp
    src/engine/match_setup.cpp
    src/engine/main_menu.cpp
    src/engine/nhl94_bugfix.cpp
    src/engine/club_logo.cpp
    src/engine/nhl94_world_bridge.cpp
    third_party/miniz/miniz.c
    third_party/miniz/miniz_tinfl.c
    third_party/miniz/miniz_tdef.c
    src/engine/nhl94_spec_adapter.c
)
add_library(nhl94_world::nhl94_world ALIAS nhl94_world)

target_include_directories(nhl94_world
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniz
)
target_compile_definitions(nhl94_world PRIVATE
    MINIZ_NO_ARCHIVE_APIS
    MINIZ_NO_STDIO
    MINIZ_NO_TIME
)

if(MSVC)
    target_compile_options(nhl94_world PRIVATE /W4 /utf-8)
else()
    target_compile_options(nhl94_world PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ROM identity check is informational at configure time. The core library and
# tests never require NHL94.bin.
if(NHL94_ROM_PATH)
    if(EXISTS "${NHL94_ROM_PATH}")
        message(STATUS "NHL94_ROM_PATH found: ${NHL94_ROM_PATH}")
        message(STATUS "Core tests still run without loading ROM bytes into git.")
    else()
        message(WARNING "NHL94_ROM_PATH is set but the file does not exist: ${NHL94_ROM_PATH}")
    endif()
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/NHL94RecompIntegrate.cmake")

if(NHL94_WORLD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
