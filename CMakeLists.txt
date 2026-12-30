# One original Xbox game, statically recompiled

cmake_minimum_required(VERSION 3.25)
project(game LANGUAGES C CXX)
if(NOT CMAKE_AR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tools/bin/llvm-ar.exe")
    set(CMAKE_AR "${CMAKE_CURRENT_SOURCE_DIR}/tools/bin/llvm-ar.exe")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(WIN32 AND CMAKE_C_COMPILER_ID STREQUAL "Clang")
    # Keep local build paths out of diagnostics in the host and bundled tools.
    add_compile_options("-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=.")
    # SDL's probe finds itoa, but the Windows import library exports _itoa.
    set(LIBC_HAS_ITOA OFF CACHE INTERNAL "Use SDL's portable integer conversion" FORCE)
endif()

# Use the pinned SDK with the local game-specific patch.
set(SDK "${CMAKE_CURRENT_SOURCE_DIR}/sdk")
if(NOT EXISTS "${SDK}/cmake/XbeRecomp.cmake")
    message(FATAL_ERROR "Follow BUILD.md to install the patched SDK first.")
endif()
include("${SDK}/cmake/XbeRecomp.cmake")

file(GLOB XBE_HOST_SOURCES CONFIGURE_DEPENDS src/*/*.cpp)
list(FILTER XBE_HOST_SOURCES EXCLUDE REGEX "/src/game/")

# build.bat passes GAME_XBE and scans it with the target `symbols`
if(GAME_XBE)
    add_xbe_scan(${GAME_XBE} game.toml)
endif()

# no config yet: the scan writes it, the change reconfigures
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS config/game.toml)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/config/game.toml)
    file(STRINGS config/game.toml GAME_SYMBOLS REGEX "^\\[symbols\\]")
endif()
if(NOT GAME_SYMBOLS)
    message(STATUS "config/game.toml is not written yet, run build.bat")
    return()
endif()

# the game's names and partitions, as config/game.toml has them
xbe_config_value(GAME_PATH game.toml path)
xbe_config_value(GAME_LIBRARY game.toml library)
xbe_config_value(GAME_TITLE game.toml title_name)
xbe_config_value(GAME_PARTITIONS game.toml partitions)
get_filename_component(GAME_XBE "${GAME_PATH}" NAME)
get_filename_component(GAME_EXE "${GAME_LIBRARY}" NAME_WLE)

# for build.bat and release.bat, and for src/common/game_info.cpp
file(WRITE ${CMAKE_BINARY_DIR}/game_exe.txt "${GAME_EXE}\n")
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/names/game_names.h @ONLY CONTENT
"#define GAME_TITLE \"${GAME_TITLE}\"
#define GAME_EXE \"${GAME_EXE}\"
#define GAME_XBE \"${GAME_XBE}\"
")

add_xbe_image(${GAME_EXE} ${GAME_XBE} game.toml ${GAME_PARTITIONS} game)
if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_link_options(${GAME_EXE} PRIVATE "-Wl,/pdbaltpath:${GAME_EXE}.pdb")
endif()
target_include_directories(${GAME_EXE} PRIVATE ${CMAKE_BINARY_DIR}/names)
set(PON_NGX "${CMAKE_CURRENT_SOURCE_DIR}/tools/ngx" CACHE PATH "Local NVIDIA NGX SDK")
configure_file(src/common/motion.h names/pon_motion.h COPYONLY)
configure_file(src/common/pon_presentation.h names/pon_presentation.h COPYONLY)
configure_file(src/common/pon_controls.h names/pon_controls.h COPYONLY)
configure_file(src/common/pon_prompts.inl names/pon_prompts.inl COPYONLY)
configure_file(src/common/temporal.inl names/pon_temporal.inl COPYONLY)
configure_file(src/common/geometry_motion.inl names/pon_geometry_motion.inl COPYONLY)
if(EXISTS "${PON_NGX}/include/nvsdk_ngx.h")
    set(ngx_inc "${PON_NGX}/include")
    set(ngx_lib "${PON_NGX}/lib/Windows_x86_64/x64/nvsdk_ngx_d.lib")
    set(ngx_dll "${PON_NGX}/lib/Windows_x86_64/rel/nvngx_dlss.dll")
else()
    set(ngx_inc "${PON_NGX}")
    set(ngx_lib "${PON_NGX}/nvsdk_ngx_d.lib")
    set(ngx_dll "${PON_NGX}/nvngx_dlss.dll")
endif()
if(EXISTS "${ngx_lib}" AND EXISTS "${ngx_dll}" AND EXISTS "${ngx_inc}/nvsdk_ngx_helpers_d3d.h")
    set_property(SOURCE "${SDK}/runtime/gpu/d3d12.cpp" APPEND PROPERTY INCLUDE_DIRECTORIES "${ngx_inc}")
    set_property(SOURCE "${SDK}/runtime/gpu/d3d12.cpp" APPEND PROPERTY COMPILE_DEFINITIONS PON_NGX=1)
    target_link_libraries(${GAME_EXE} PRIVATE "${ngx_lib}")
    configure_file("${ngx_dll}" "${CMAKE_BINARY_DIR}/nvngx_dlss.dll" COPYONLY)
endif()

# Embed the upstream AMD FSR 1 shader sources so the executable is portable.
foreach(header ffx_a ffx_fsr1)
    set(path "${CMAKE_CURRENT_SOURCE_DIR}/src/common/fsr/${header}.h")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" shader)
    file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/names/${header}.inc" @ONLY
         CONTENT "R\"AMD(\n@shader@\n)AMD\"")
endforeach()

