cmake_minimum_required(VERSION 3.20)
project(ReccaNESRecomp C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# NESRecomp framework checkout (git submodule in a published tree).
set(NESRECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/framework" CACHE PATH "NESRecomp engine checkout")

set(NESRECOMP_BACKEND "cycle" CACHE STRING "CPU backend: cycle or legacy")
set_property(CACHE NESRECOMP_BACKEND PROPERTY STRINGS cycle legacy)

if(NOT NESRECOMP_BACKEND STREQUAL "cycle")
    message(FATAL_ERROR "The legacy backend is retained only for reference; use the cycle backend.")
endif()

set(NESRECOMP_ROM "" CACHE FILEPATH "Original Summer Carnival '92: Recca ROM (not distributed)")
set(NESRECOMP_CYCLE_SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/cyc_seeds.txt" CACHE FILEPATH "Cycle coverage seeds")
set(NESRECOMP_CYCLE_CAPTURES "${CMAKE_CURRENT_SOURCE_DIR}/cyc_captures.txt" CACHE FILEPATH "CPU RAM code captures (optional)")
set(NESRECOMP_HOST_COMPILER "" CACHE FILEPATH "Prebuilt host NESRecomp compiler")
set(NESRECOMP_HEADLESS OFF CACHE BOOL "Build without SDL window/audio support")

if(NOT EXISTS "${NESRECOMP_ROM}")
    message(FATAL_ERROR "Set NESRECOMP_ROM to a legally obtained Summer Carnival '92: Recca (Japan) NES ROM")
endif()

set(RECCA_SWITCH OFF)
if(NINTENDO_SWITCH OR CMAKE_SYSTEM_NAME STREQUAL "NintendoSwitch")
    set(RECCA_SWITCH ON)
    set(DKP "$ENV{DEVKITPRO}")
    if(NOT DKP)
        set(DKP "/opt/devkitpro")
    endif()
    if(NOT EXISTS "${DKP}/tools/bin/elf2nro" OR NOT EXISTS "${DKP}/tools/bin/nacptool")
        message(FATAL_ERROR "devkitPro tools not found under ${DKP}; install devkitA64")
    endif()
    if(NOT EXISTS "${NESRECOMP_HOST_COMPILER}")
        message(FATAL_ERROR "Switch cross-builds need NESRECOMP_HOST_COMPILER: build framework/recompiler natively first")
    endif()
    # The Switch target must be windowed; the desktop launcher UI is omitted initially.
    # The SDL2 host still supplies the game window, audio and controller input.
    set(NESRECOMP_HEADLESS OFF CACHE BOOL "Keep the Switch game host windowed" FORCE)
    set(NESRECOMP_RECOMP_UI OFF CACHE STRING "Disable desktop launcher UI on Switch" FORCE)
endif()

include("${NESRECOMP_ROOT}/runner/cyc/project.cmake")
nesrecomp_add_cycle_game(ReccaRecomp
    ROM "${NESRECOMP_ROM}"
    GAME_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/game.toml"
    RECOMPILER "${NESRECOMP_HOST_COMPILER}"
    SEED_FILE "${NESRECOMP_CYCLE_SEEDS}"
    PLAYERS 1)

if(RECCA_SWITCH)
    set(DKP "$ENV{DEVKITPRO}")
    if(NOT DKP)
        set(DKP "/opt/devkitpro")
    endif()

    target_compile_definitions(ReccaRecomp PRIVATE __SWITCH__)
    target_compile_options(ReccaRecomp PRIVATE -O2 -fno-strict-aliasing -w -g0)
    target_link_directories(ReccaRecomp PRIVATE "${DKP}/portlibs/switch/lib" "${DKP}/libnx/lib")
    target_link_libraries(ReccaRecomp PRIVATE EGL glapi drm_nouveau nx m)

    set(NRO_NAME "ReccaNX" CACHE STRING "Title shown in the homebrew menu")
    set(NRO_AUTHOR "SodaSoba1" CACHE STRING "Author shown in the homebrew menu")
    set(NRO_VERSION "0.1-nx" CACHE STRING "Version shown in the homebrew menu")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/icon.jpg")
        set(NRO_ICON_DEFAULT "${CMAKE_CURRENT_SOURCE_DIR}/icon.jpg")
    else()
        set(NRO_ICON_DEFAULT "${DKP}/libnx/default_icon.jpg")
    endif()
    set(NRO_ICON "${NRO_ICON_DEFAULT}" CACHE FILEPATH "256x256 JPEG icon")

    add_custom_command(OUTPUT recca.nacp
        COMMAND "${DKP}/tools/bin/nacptool" --create "${NRO_NAME}" "${NRO_AUTHOR}" "${NRO_VERSION}" recca.nacp
        VERBATIM)
    add_custom_command(OUTPUT recca.nro
        COMMAND "${DKP}/tools/bin/elf2nro" $<TARGET_FILE:ReccaRecomp> recca.nro --icon=${NRO_ICON} --nacp=recca.nacp
        DEPENDS ReccaRecomp recca.nacp ${NRO_ICON}
        VERBATIM)
    add_custom_target(recca_nro ALL DEPENDS recca.nro)
endif()
