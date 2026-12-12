# Cycle-accurate NES runtime and Nintendo Switch SDL2 host.
set(NESRECOMP_CYC_DIR ${CMAKE_CURRENT_LIST_DIR})
include(${NESRECOMP_CYC_DIR}/ppu_implementation.cmake)
set(NESRECOMP_CYC_SOURCES
 ${NESRECOMP_CYC_DIR}/cpu6502.c ${NESRECOMP_CYC_DIR}/cpu6502_interp.c
 ${NESRECOMP_CYC_DIR}/hw_machine.c ${NESRECOMP_CYC_DIR}/hw_mapper.c
 ${NESRECOMP_CYC_DIR}/hw_fds.c ${NESRECOMP_CYC_DIR}/hw_fds_audio.c ${NESRECOMP_CYC_DIR}/hw_fds_hle.c
 ${NESRECOMP_CYC_DIR}/vendor/emu2413/emu2413.c ${NESRECOMP_CYC_DIR}/hw_ppu.c
 ${NESRECOMP_CYC_DIR}/hw_apu.c ${NESRECOMP_CYC_DIR}/hw_palette.c
 ${NESRECOMP_CYC_DIR}/cyc_trace.c ${NESRECOMP_CYC_DIR}/cyc_ring.c ${NESRECOMP_CYC_DIR}/cyc_run.c
 ${NESRECOMP_CYC_DIR}/cyc_ramview.c ${NESRECOMP_CYC_DIR}/cyc_host.c ${NESRECOMP_CYC_DIR}/cyc_accuracycoin.c
 ${NESRECOMP_CYC_DIR}/cyc_png.c ${NESRECOMP_CYC_DIR}/cyc_disk_action.c ${NESRECOMP_CYC_DIR}/cyc_overlay.c
 ${NESRECOMP_CYC_DIR}/cyc_fds_bios.c ${NESRECOMP_CYC_DIR}/cyc_host_extras_none.c
 ${NESRECOMP_CYC_DIR}/cyc_session.c ${NESRECOMP_CYC_DIR}/cyc_hooks.c ${NESRECOMP_CYC_DIR}/cyc_mod.c
 ${NESRECOMP_CYC_DIR}/cyc_state.c ${NESRECOMP_CYC_DIR}/cyc_video.c ${NESRECOMP_CYC_DIR}/cyc_render.c
 ${NESRECOMP_CYC_DIR}/cyc_sprites.c
 ${NESRECOMP_CYC_DIR}/../src/mod_function_hooks.c ${NESRECOMP_CYC_DIR}/../src/mod_savestate.c
 ${NESRECOMP_CYC_DIR}/../src/rollback/nes_session_config.c)
set(NESRECOMP_CYC_INCLUDE_DIRS ${NESRECOMP_CYC_DIR} ${NESRECOMP_CYC_DIR}/../include)
set(NESRECOMP_CYC_LIBRARIES m)

# Present the picture through deko3d instead of SDL's software renderer, so
# the GPU does the scaling. Enabled by default; when the devkitPro deko3d
# library or uam (its shader compiler) is missing, the build keeps SDL video
# and still runs.
option(RECCA_DEKO3D "Use deko3d for GPU presentation on the Switch" ON)
set(NESRECOMP_CYC_HELPER_TEST_SOURCES ${NESRECOMP_CYC_DIR}/cyc_helper_test.c)
function(nesrecomp_cyc_enable_sdl target)
 if(NOT NINTENDO_SWITCH AND NOT CMAKE_SYSTEM_NAME STREQUAL "NintendoSwitch")
  message(FATAL_ERROR "${target}: Switch SDL2 host required.")
 endif()
 set(_nes_dkp "$ENV{DEVKITPRO}")
 if(NOT _nes_dkp)
  set(_nes_dkp "/opt/devkitpro")
 endif()
 if(NOT EXISTS "${_nes_dkp}/portlibs/switch/include/SDL2/SDL.h")
  message(FATAL_ERROR "${target}: Switch SDL2 headers missing; install switch-sdl2.")
 endif()
 if(NOT PKG_CONFIG_EXECUTABLE)
  find_program(PKG_CONFIG_EXECUTABLE NAMES aarch64-none-elf-pkg-config HINTS "${_nes_dkp}/portlibs/switch/bin" NO_CMAKE_FIND_ROOT_PATH)
 endif()
 if(NOT PKG_CONFIG_EXECUTABLE)
  message(FATAL_ERROR "${target}: aarch64-none-elf-pkg-config missing; install switch-pkg-config.")
 endif()
 find_package(PkgConfig REQUIRED)
 pkg_check_modules(SDL2 REQUIRED STATIC sdl2)
 target_sources(${target} PRIVATE ${NESRECOMP_CYC_DIR}/cyc_sdl.c ${NESRECOMP_CYC_DIR}/cyc_input.c ${NESRECOMP_CYC_DIR}/cyc_settings.c ${NESRECOMP_CYC_DIR}/cyc_tcp.c)
 target_include_directories(${target} PRIVATE ${SDL2_STATIC_INCLUDE_DIRS})
 target_compile_options(${target} PRIVATE ${SDL2_STATIC_CFLAGS_OTHER})
 target_link_directories(${target} PRIVATE ${SDL2_STATIC_LIBRARY_DIRS})
 target_link_options(${target} PRIVATE ${SDL2_STATIC_LDFLAGS_OTHER})
 target_link_libraries(${target} PRIVATE ${SDL2_STATIC_LIBRARIES} ${NESRECOMP_CYC_LIBRARIES})
 target_compile_definitions(${target} PRIVATE CYC_WITH_SDL __SWITCH__)
 set_property(TARGET ${target} PROPERTY NESRECOMP_CYC_SDL TRUE)
 message(STATUS "${target}: Nintendo Switch SDL2 host enabled")
endfunction()

function(nesrecomp_cyc_enable_deko3d target)
 set(_nes_dkp "$ENV{DEVKITPRO}")
 if(NOT _nes_dkp)
  set(_nes_dkp "/opt/devkitpro")
 endif()
 find_program(CYC_UAM_EXECUTABLE NAMES uam HINTS "${_nes_dkp}/tools/bin")
 find_library(CYC_DEKO3D_LIBRARY NAMES deko3d HINTS "${_nes_dkp}/libnx/lib")
 find_path(CYC_DEKO3D_INCLUDE_DIR NAMES deko3d.h HINTS "${_nes_dkp}/libnx/include")
 if(NOT CYC_UAM_EXECUTABLE OR NOT CYC_DEKO3D_LIBRARY OR NOT CYC_DEKO3D_INCLUDE_DIR)
  message(STATUS "${target}: deko3d video unavailable (dkp-pacman -S deko3d uam); using SDL video")
  return()
 endif()
 find_package(Python3 REQUIRED COMPONENTS Interpreter)
 set(_cyc_glsl "${NESRECOMP_CYC_DIR}/deko3d")
 set(_cyc_gen "${CMAKE_CURRENT_BINARY_DIR}/deko3d-shaders")
 set(_cyc_header "${_cyc_gen}/cyc_deko3d_shaders.h")
 file(MAKE_DIRECTORY "${_cyc_gen}")
 set(_cyc_dksh)
 foreach(_cyc_shader picture_vsh picture_fsh)
  if(_cyc_shader STREQUAL "picture_vsh")
   set(_cyc_stage vert)
  else()
   set(_cyc_stage frag)
  endif()
  set(_cyc_out "${_cyc_gen}/${_cyc_shader}.dksh")
  add_custom_command(
   OUTPUT "${_cyc_out}"
   COMMAND "${CYC_UAM_EXECUTABLE}" -s "${_cyc_stage}" -o "${_cyc_out}" "${_cyc_glsl}/${_cyc_shader}.glsl"
   DEPENDS "${_cyc_glsl}/${_cyc_shader}.glsl"
   COMMENT "Compiling ${_cyc_shader}.glsl with uam"
   VERBATIM)
  list(APPEND _cyc_dksh "${_cyc_out}")
 endforeach()
 add_custom_command(
  OUTPUT "${_cyc_header}"
  COMMAND "${Python3_EXECUTABLE}" "${NESRECOMP_CYC_DIR}/../../tools/cyc/dksh_to_header.py" "${_cyc_header}"
          "cyc_deko3d_vsh_dksh=${_cyc_gen}/picture_vsh.dksh"
          "cyc_deko3d_fsh_dksh=${_cyc_gen}/picture_fsh.dksh"
  DEPENDS ${_cyc_dksh} "${NESRECOMP_CYC_DIR}/../../tools/cyc/dksh_to_header.py"
  COMMENT "Generating cyc_deko3d_shaders.h"
  VERBATIM)
 add_custom_target(${target}_deko3d_shaders DEPENDS "${_cyc_header}")
 add_dependencies(${target} ${target}_deko3d_shaders)
 target_sources(${target} PRIVATE ${NESRECOMP_CYC_DIR}/cyc_deko3d.c)
 target_include_directories(${target} PRIVATE "${_cyc_gen}" "${CYC_DEKO3D_INCLUDE_DIR}")
 target_compile_definitions(${target} PRIVATE RECCA_DEKO3D=1)
 target_link_libraries(${target} PRIVATE "${CYC_DEKO3D_LIBRARY}")
 message(STATUS "${target}: deko3d video enabled")
endfunction()
