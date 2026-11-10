cmake_minimum_required(VERSION 3.16)
project(moshi_ui_sim C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# SDL2 opens the desktop window (installed via Homebrew: brew install sdl2).
# For the browser demo (Emscripten), SDL2 comes with Emscripten instead.
if(EMSCRIPTEN)
    add_compile_options(-sUSE_SDL=2)
else()
    find_package(SDL2 REQUIRED)
endif()

# LVGL, pinned to an exact release so builds are reproducible.
# Downloaded automatically into build/_deps on first configure.
# LVGL finds ../lv_conf.h (this folder) automatically.
include(FetchContent)
set(CONFIG_LV_BUILD_DEMOS    OFF CACHE BOOL "" FORCE)  # we don't use LVGL's demos,
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)  # examples,
set(CONFIG_LV_USE_THORVG     OFF CACHE BOOL "" FORCE)  # or vector graphics
FetchContent_Declare(
    lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG        v9.6.0
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(lvgl)
if(NOT EMSCRIPTEN)
    target_link_libraries(lvgl PUBLIC SDL2::SDL2)
endif()

add_executable(moshi_sim
    src/main.c
    src/pet/pet.c
    src/ui/ui.c
    src/ui/parts.c
    src/ui/power.c
    src/ui/battery.c
    src/sync/sync.c
    src/third_party/cjson/cJSON.c
    src/ui/screen_agenda.c
    src/ui/screen_home.c
    src/ui/screen_log.c
    src/ui/screen_mochi.c
    src/ui/mochi.c
    src/ui/gear.c
    src/ui/haptics.c
    src/ui/sprites.c
    src/ui/assets.c
    src/ui/fonts/mico_16.c
    src/ui/fonts/mico_20.c
    src/ui/fonts/mico_40.c
)
target_include_directories(moshi_sim PRIVATE src src/ui)
target_link_libraries(moshi_sim PRIVATE lvgl)

# The browser demo: emcmake cmake -B build-web && cmake --build build-web (see ../demo/README.md)
if(EMSCRIPTEN)
    set_target_properties(moshi_sim PROPERTIES SUFFIX ".js")
    target_link_options(moshi_sim PRIVATE -sUSE_SDL=2 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=33554432
        -sEXPORTED_RUNTIME_METHODS=ccall -sENVIRONMENT=web -O2)
    target_compile_options(moshi_sim PRIVATE -O2)
endif()
