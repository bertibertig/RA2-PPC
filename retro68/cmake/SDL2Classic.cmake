# RA2 PPC, GNU General Public License version 3 (LICENSE).
# Wraps the vendored laulandn/sdl2macos9 fork's own GNU Makefile
# (SDL-main/Makefile.r68ppc) as a CMake external build, since that fork's
# CMakeLists.txt has no RetroPPC/macosclassic platform support.
#
# Taken over from JA2 PPC (its SDL2 migration plan has the
# rationale). This module only produces libSDL2.a / libSDL2main.a; it does
# not link them into any target. That happens where the target is
# defined, once game code actually needs SDL2.
#
# Defines, after including this module:
#   RA2PPC_SDL2                - custom target that builds the static libs
#   SDL2_CLASSIC_INCLUDE_DIR   - SDL2 public header directory
#   SDL2_CLASSIC_LIBRARY       - path to libSDL2.a
#   SDL2_CLASSIC_MAIN_LIBRARY  - path to libSDL2main.a
#   SDL2::Classic              - IMPORTED STATIC target exposing the above

include(ExternalProject)

set(SDL2_CLASSIC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sdl2macos9")
set(SDL2_CLASSIC_SRC_DIR "${SDL2_CLASSIC_ROOT}/SDL-main")
set(SDL2_CLASSIC_INCLUDE_DIR "${SDL2_CLASSIC_SRC_DIR}/include")
# The fork's Makefile builds in its own tree. Each build dir gets its
# own copy of the sources (objects excluded), so build dirs with different
# toolchains or flags never share objects or libraries.
set(SDL2_CLASSIC_BUILD_ROOT "${CMAKE_BINARY_DIR}/sdl2macos9")
set(SDL2_CLASSIC_BUILD_DIR "${SDL2_CLASSIC_BUILD_ROOT}/SDL-main")
set(SDL2_CLASSIC_LIBRARY "${SDL2_CLASSIC_BUILD_DIR}/libSDL2.a")
set(SDL2_CLASSIC_MAIN_LIBRARY "${SDL2_CLASSIC_BUILD_DIR}/libSDL2main.a")
# Port-local fixes to the fork, applied to the copy after every sync (rsync
# restores the pristine files first). Keep them small; see the patch headers.
set(SDL2_CLASSIC_PATCH_DIR "${CMAKE_CURRENT_SOURCE_DIR}/patches/sdl2macos9")
# ExternalProject requires an existing, non-empty SOURCE_DIR at configure time.
file(MAKE_DIRECTORY "${SDL2_CLASSIC_BUILD_ROOT}")
file(TOUCH "${SDL2_CLASSIC_BUILD_ROOT}/.mana-sdl-copy")

if(NOT EXISTS "${SDL2_CLASSIC_SRC_DIR}/Makefile.r68ppc")
    message(FATAL_ERROR
        "retro68/third_party/sdl2macos9 is missing or not checked out. "
        "Run: git submodule update --init --recursive")
endif()

find_program(RA2_MAKE_EXECUTABLE make REQUIRED)

get_filename_component(SDL2_CLASSIC_TOOLCHAIN_BINDIR
    "${CMAKE_C_COMPILER}" DIRECTORY)
set(SDL2_CLASSIC_CURSOR_DEVICES_GLUE
    "${SDL2_CLASSIC_TOOLCHAIN_BINDIR}/../universal/libppc/CursorDevicesGlue.o")

# CPPFLAGS omits SDL_MACOSCLASSIC_DRAWSPROCKET, SDL_MACOSCLASSIC_
# INPUTSPROCKET, and SDL_MACOSCLASSIC_AGL (all three genuinely optional at
# the source level; the .c files that need them are guarded exactly by
# these defines with no other header-level dependency). Passing CPPFLAGS on
# the make command line overrides the fork's own Makefile.r68ppc "+="
# assignment entirely (make command-line variables take precedence over
# in-makefile assignments), so this reliably disables all three without
# patching the vendored Makefile.
#
# SDL_VIDEO_OPENGL itself, however, is NOT controlled by any of the above:
# SDL-main/include/SDL_config_macosclassic.h unconditionally sets it to 1,
# so macvideo.c/macevents.c always reference a fixed set of GL hookup
# functions regardless of SDL_MACOSCLASSIC_AGL. With AGL disabled, macgl.c
# (the only file that implements them) compiles to nothing, which leaves
# those references unresolved at link time (verified). The Retro68
# toolchain has no AGL import library to link against anyway (verified: no
# aglCreateContext symbol in any toolchain .a), and the fork's bundled
# software-GL alternative (mactinygl.c, SDL_MACOSCLASSIC_TINYGL) pulls in a
# full software rasterizer the game does not need. Any CMake target that links
# SDL2::Classic must therefore also compile retro68/Platform/sdl2_gl_stub.c, which
# provides no-op stand-ins for exactly those hookup functions; the game never
# calls the SDL_GL_* API (SDL is used in Platform/sdl.c only).
#
# MAC_DEBUG makes the fork write a line to stderr (a file on the Mac) and
# flush it on every event poll and window call; on the PowerBook that cost
# most of each frame. RA2_SDL2_DEBUG turns it back on for backend debugging.
option(RA2_SDL2_DEBUG "Build the SDL2 fork with its MAC_DEBUG stderr tracing" OFF)
set(SDL2_CLASSIC_CPPFLAGS "-I./include -D__MACOSCLASSIC__")
if(RA2_SDL2_DEBUG)
    string(APPEND SDL2_CLASSIC_CPPFLAGS " -DMAC_DEBUG=1")
endif()
# Since upstream ecad0d6 the fork puts the Sprocket defines into its default
# CFLAGS ("?="), so CFLAGS is pinned here as well: the fork's previous
# defaults plus -O2 (the fork's own default builds without optimization).
set(SDL2_CLASSIC_CFLAGS "-O2 -g -Wall -Wshadow -Wno-unused-variable")

# BUILDING_FOR_PRE9 is required for the OS 8.6-9.2.2 target range (AGENTS.md
# "Toolchain And Target Platform"); it is added once the pre-9 code paths
# have been verified on an 8.6 install per the migration plan's stage 8.
# Until then, keep the default (9.x-shaped) code path so the base library
# integration can be validated first.

ExternalProject_Add(RA2PPC_SDL2
    SOURCE_DIR "${SDL2_CLASSIC_BUILD_ROOT}"
    BUILD_IN_SOURCE 1
    BUILD_ALWAYS 1
    CONFIGURE_COMMAND ""
    # rsync keeps timestamps, so make only rebuilds what changed upstream.
    BUILD_COMMAND rsync -a --delete --exclude=*.o --exclude=*.a --exclude=*.d
            --exclude=.git "${SDL2_CLASSIC_ROOT}/" "${SDL2_CLASSIC_BUILD_ROOT}/"
        COMMAND ${CMAKE_COMMAND} -DPATCH_DIR=${SDL2_CLASSIC_PATCH_DIR}
            -P ${CMAKE_CURRENT_LIST_DIR}/ApplyPatches.cmake
        COMMAND ${RA2_MAKE_EXECUTABLE} -C SDL-main -f Makefile.r68ppc
        CC=${CMAKE_C_COMPILER}
        AR=powerpc-apple-macos-ar
        RANLIB=powerpc-apple-macos-ranlib
        CPPFLAGS=${SDL2_CLASSIC_CPPFLAGS}
        CFLAGS=${SDL2_CLASSIC_CFLAGS}
        CURSOR_DEVICES_GLUE=${SDL2_CLASSIC_CURSOR_DEVICES_GLUE}
    BUILD_BYPRODUCTS "${SDL2_CLASSIC_LIBRARY}" "${SDL2_CLASSIC_MAIN_LIBRARY}"
    INSTALL_COMMAND ""
    LOG_BUILD ON
)

add_library(SDL2::Classic STATIC IMPORTED GLOBAL)
set_target_properties(SDL2::Classic PROPERTIES
    IMPORTED_LOCATION "${SDL2_CLASSIC_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${SDL2_CLASSIC_INCLUDE_DIR}"
)

add_library(SDL2::ClassicMain STATIC IMPORTED GLOBAL)
set_target_properties(SDL2::ClassicMain PROPERTIES
    IMPORTED_LOCATION "${SDL2_CLASSIC_MAIN_LIBRARY}"
)

# target_link_sdl2_classic(<target>)
#
# Links a Retro68 add_application() target against the vendored SDL2 fork,
# including the ordering/library fixes this integration needs beyond a
# plain target_link_libraries() call:
#
#  - CMake's toolchain-file ABI detection appends a trailing
#    "--start-group -lgcc -lc -lretrocrt -lInterfaceLib --end-group" after
#    every target's own libraries. -lretrocrt's startup object
#    (ppcstart.c.obj) needs `.main`, which only libSDL2main.a provides
#    (src/main/macosclassic/SDL_main.c defines `main` and calls the game's
#    SDL_main()). Because that startup object is inside the trailing
#    group and libSDL2main.a is not, a plain link leaves `.main`
#    unresolved: ld only pulls an archive member to satisfy a symbol that
#    is undefined *at the time it scans that archive*, and nothing before
#    libSDL2main.a in the link line references `main` (verified: the
#    ExternalProject_Add above's produced .a does contain a `.main`/`main`
#    pair; the failure is purely link-order, not a missing symbol).
#    Passing libSDL2main.a with --whole-archive forces every member
#    (including `main`) to be pulled in unconditionally, so it is already
#    a defined global symbol by the time -lretrocrt's startup object needs
#    it (verified fix).
#  - ThreadsLib/MathLib/m: see the CPPFLAGS comment above for why these are
#    always required, independent of any game feature usage.
#
# The caller must still add retro68/Platform/sdl2_gl_stub.c to its own sources (see
# the CPPFLAGS comment above); it is deliberately not folded into
# libSDL2.a so that non-SDL2 targets are unaffected.
function(target_link_sdl2_classic TARGET_NAME)
    add_dependencies(${TARGET_NAME} RA2PPC_SDL2)
    target_link_options(${TARGET_NAME} PRIVATE
        "LINKER:--whole-archive,${SDL2_CLASSIC_MAIN_LIBRARY},--no-whole-archive")
    target_link_libraries(${TARGET_NAME} SDL2::Classic ThreadsLib MathLib m)
endfunction()
