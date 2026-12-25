cmake_minimum_required(VERSION 3.24)
project(apeiron_port VERSION 1.0.0 LANGUAGES C)

# Windows: link the C runtime statically, so the game needs no Visual C++
# redistributable on the player's machine (SDL3 below follows this too).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# SDL3, pinned to the release-3.4.22 commit. Built statically so the game is
# one executable on every platform.
include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG 4efb4a0d95e8187a77f2574d197e6843e483c5bf # release-3.4.22
  GIT_SHALLOW FALSE)
FetchContent_MakeAvailable(SDL3)

if(MSVC)
  add_compile_options(/W4 /wd4200 /D_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

# Platform layer: stands in for the parts of Mac OS the game used.
add_library(macshim STATIC
  src/platform/resfile.c
  src/platform/palette.c
  src/platform/pict.c
  src/platform/ppat.c
  src/platform/blit.c
  src/platform/video.c
  src/platform/sound.c
  src/platform/input.c
  src/platform/timing.c
  src/platform/text.c
  src/platform/cicn.c)
target_include_directories(macshim PUBLIC src/platform)
target_link_libraries(macshim PUBLIC SDL3::SDL3-static)
if(UNIX)
  target_link_libraries(macshim PUBLIC m)
endif()

# Sprite engine (port of Ambrosia's Animation Tool) and game data tables.
add_library(apeiron_engine STATIC
  src/engine/anim.c
  src/game/sheets.c
  src/game/game.c
  src/game/creatures.c
  src/game/panel.c
  src/game/prefs.c
  src/game/settings.c
  src/game/screens.c)
target_include_directories(apeiron_engine PUBLIC src/engine src/game)
target_link_libraries(apeiron_engine PUBLIC macshim)

# The game. A windowed program on Windows (no console) and an app bundle on
# macOS; the test options still print to a redirected stdout.
add_executable(apeiron WIN32 MACOSX_BUNDLE src/game/main.c)
target_link_libraries(apeiron PRIVATE apeiron_engine)
if(APPLE)
  set_target_properties(apeiron PROPERTIES
    OUTPUT_NAME "Apeiron"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/scripts/macos/Info.plist.in"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.apeiron-port.apeiron"
    MACOSX_BUNDLE_BUNDLE_NAME "Apeiron"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
endif()

# Asset viewer: checks the decoders and engine against a user's extracted data folder.
add_executable(apeiron-viewer src/viewer/viewer.c)
target_link_libraries(apeiron-viewer PRIVATE apeiron_engine)
