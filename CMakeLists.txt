# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)
project(cardputer_morse C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# DEVICE: Linux framebuffer + evdev keyboard + ALSA + GPIO paddle (CardputerZero).
# DESKTOP: SDL2 window, keyboard and audio, for development on a PC.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
    set(_default_target DEVICE)
else()
    set(_default_target DESKTOP)
endif()
set(CM_TARGET ${_default_target} CACHE STRING "DEVICE or DESKTOP")
set_property(CACHE CM_TARGET PROPERTY STRINGS DEVICE DESKTOP)
option(CM_BUILD_APP "Build the LVGL app (off = core library and tests only)" ON)
message(STATUS "Cardputer Morse target: ${CM_TARGET}")

# ---------------------------------------------------------------- core
add_library(morse_core STATIC
    src/core/audio_engine.cpp
    src/core/audio_problem.cpp
    src/core/clips.cpp
    src/core/cw_decoder.cpp
    src/core/decode_log.cpp
    src/core/text_source.cpp
    src/core/exchange.cpp
    src/core/qso_sim.cpp
    src/core/bluetooth.cpp
    src/core/pota.cpp
    src/core/fist.cpp
    src/core/custom_lists.cpp
    src/core/key_decoder.cpp
    src/core/keyer.cpp
    src/core/koch.cpp
    src/core/log.cpp
    src/core/morse_table.cpp
    src/core/settings.cpp
    src/core/timing.cpp
    src/core/tone.cpp
    src/core/trainer.cpp
)
target_include_directories(morse_core PUBLIC src)
target_compile_options(morse_core PRIVATE -Wall -Wextra)
find_package(Threads REQUIRED)
target_link_libraries(morse_core PUBLIC Threads::Threads)

enable_testing()
add_executable(test_core tests/test_core.cpp)
target_link_libraries(test_core PRIVATE morse_core)
add_test(NAME core COMMAND test_core WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
add_executable(test_cw tests/test_cw.cpp)
target_link_libraries(test_cw PRIVATE morse_core)
add_test(NAME cw_decoder COMMAND test_cw)

if(NOT CM_BUILD_APP)
    return()
endif()

# ---------------------------------------------------------------- LVGL
include(FetchContent)
# Same workarounds as M5Stack's CardputerZero LVGL example: no Helium/NEON
# assembly, which does not assemble with plain binutils.
set(LV_USE_OS        "NONE" CACHE STRING "" FORCE)
set(LV_USE_DRAW_SW_ASM 0     CACHE BOOL   "" FORCE)
set(LV_USE_NEMA_GFX  0       CACHE BOOL   "" FORCE)
FetchContent_Declare(
    lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG        v9.2.2
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(lvgl)
get_target_property(_lvgl_src lvgl SOURCES)
if(_lvgl_src)
    list(FILTER _lvgl_src EXCLUDE REGEX "\\.S$")
    set_target_properties(lvgl PROPERTIES SOURCES "${_lvgl_src}")
endif()
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE=1)
target_include_directories(lvgl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/lvgl_conf)

# ---------------------------------------------------------------- app
add_executable(cardputer-morse
    src/main.cpp
    src/platform/keys.cpp
    src/ui/app.cpp
    src/ui/screens.cpp
    src/ui/theme.cpp
    src/ui/training.cpp
    src/ui/decode.cpp
    src/ui/reading.cpp
    src/ui/exchange.cpp
    src/ui/qso_sim.cpp
    src/ui/bluetooth.cpp
    src/ui/layout_check.cpp
    src/ui/practice_extra.cpp
)
target_compile_options(cardputer-morse PRIVATE -Wall -Wextra)

# Version from packaging/meta.env, revision from git (shown on About).
file(STRINGS packaging/meta.env _ver_line REGEX "^PKG_VERSION=")
string(REGEX REPLACE "^PKG_VERSION=" "" CM_VERSION "${_ver_line}")
execute_process(COMMAND git rev-parse --short HEAD
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                OUTPUT_VARIABLE CM_GIT_REV OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET)
if(NOT CM_GIT_REV)
    set(CM_GIT_REV "unknown")
endif()
string(TIMESTAMP CM_BUILD_DATE "%Y-%m-%d" UTC)
target_compile_definitions(cardputer-morse PRIVATE
    CM_VERSION="${CM_VERSION}" CM_GIT_REV="${CM_GIT_REV}" CM_BUILD_DATE="${CM_BUILD_DATE}")
message(STATUS "Cardputer Morse ${CM_VERSION} (${CM_GIT_REV})")
target_link_libraries(cardputer-morse PRIVATE morse_core lvgl m)

if(CM_TARGET STREQUAL "DEVICE")
    target_compile_definitions(lvgl PUBLIC CM_DEVICE=1)
    target_compile_definitions(cardputer-morse PRIVATE CM_DEVICE=1)
    find_package(ALSA REQUIRED)
    target_sources(cardputer-morse PRIVATE
        src/platform/audio_alsa.cpp
        src/platform/capture_alsa.cpp
        src/platform/capture_wav.cpp
        src/platform/keys_evdev.cpp
        src/platform/paddle_gpio.cpp
    )
    target_link_libraries(cardputer-morse PRIVATE ALSA::ALSA)
else()
    target_compile_definitions(lvgl PUBLIC CM_DESKTOP=1)
    target_compile_definitions(cardputer-morse PRIVATE CM_DESKTOP=1)
    find_package(SDL2 REQUIRED)
    target_include_directories(lvgl PUBLIC ${SDL2_INCLUDE_DIRS})
    target_sources(cardputer-morse PRIVATE
        src/platform/audio_sdl.cpp
        src/platform/capture_sdl.cpp
        src/platform/capture_wav.cpp
        src/platform/keys_sdl.cpp
    )
    target_link_libraries(lvgl PUBLIC ${SDL2_LIBRARIES})
    target_link_libraries(cardputer-morse PRIVATE ${SDL2_LIBRARIES})
endif()

# Cross builds from a host with glibc >= 2.38 for an older device image.
option(CM_GLIBC_COMPAT "Shim glibc 2.38 symbols for older device images" OFF)
if(CM_GLIBC_COMPAT)
    target_sources(cardputer-morse PRIVATE src/platform/glibc_compat.c)
endif()

install(TARGETS cardputer-morse RUNTIME DESTINATION bin)
