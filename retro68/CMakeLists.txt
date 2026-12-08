# RA2 PPC, GNU General Public License version 3 (LICENSE).
# The Mac OS 9 PowerPC build (Retro68), taken over from Siedler 4 PPC.
cmake_minimum_required(VERSION 3.10)
project(RA2PPC C CXX)

# Path to the user's own game data (local.env, never committed).
set(RA2_INSTALL_DIR "" CACHE PATH "Alarmstufe Rot 2 installation (ra2.mix, language.mix, ...)")
set(RA2_LANGUAGE "german" CACHE STRING "Game language (german, english)")
option(RA2_DEBUG_BUILD "Write RA2PPC-Debug.log" ON)
option(RA2_PROFILE "Build the frame profiler and write RA2PROF.csv" OFF)
# Phase 9: the Yuri's Revenge program (gamemd.exe) from the same sources
# (docs/plan.md "Phase 9 plan"). Its port data come from gamemd.exe and
# it gets its own creator, so both applications live on one Mac.
option(RA2_YURI "Build Yuri's Revenge (gamemd.exe) instead of Red Alert 2 (game.exe)" OFF)
if(RA2_YURI)
    set(RA2_EXE gamemd.exe)
    set(RA2_CREATOR RA2Y)
else()
    set(RA2_EXE game.exe)
    set(RA2_CREATOR RA2P)
endif()
set_property(CACHE RA2_LANGUAGE PROPERTY STRINGS german english)

if(NOT CMAKE_SYSTEM_NAME MATCHES "RetroPPC")
    message(FATAL_ERROR
        "Use a Retro68 toolchain: -DCMAKE_TOOLCHAIN_FILE=.../powerpc-apple-macos/cmake/retroppc.toolchain.cmake "
        "(the Linux host build is tools/host_run.sh)")
endif()

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/SDL2Classic.cmake)

# The platform layer: the Windows and third-party APIs game.exe imports
# (C/C++). host.c is the Linux host build's shell and stays out of this
# list (tools/host_run.sh reads the lists from here).
set(RA2_PLATFORM_SOURCES
    Platform/ra2_trace.c
    Platform/win32_file.c
    Platform/win32_msg.c
    Platform/win32_window.c
    Platform/cursor.c
    Platform/fps.c
    Platform/win32_ini.c
    Platform/win32_misc.c
    Platform/win32_mapping.c
    Platform/win32_storage.c
    Platform/win32_registry.c
    Platform/gdi_text.c
    Platform/ddraw.cpp
    Platform/dsound.cpp
    Platform/binkw32.cpp
)
# The Westwood library inside game.exe (retro68/WWLib/WWLib.cmake defines
# RA2_WWLIB_SOURCES once it exists).
set(RA2_WWLIB_SOURCES)
include(WWLib/WWLib.cmake OPTIONAL)
# The reconstructed game (C++), one file per original source file.
set(RA2_GAME_SOURCES
    RA2/Audio.cpp
    RA2/Audiodrv.cpp
    RA2/Audioevt.cpp
    RA2/Audioidx.cpp
    RA2/Audiostr.cpp
    RA2/Binkmovie.cpp
    RA2/Campaign.cpp
    RA2/Ccini.cpp
    RA2/Cell.cpp
    RA2/Conquer.cpp
    RA2/Dialog.cpp
    RA2/Display.cpp
    RA2/Egos.cpp
    RA2/Gdlgsupp.cpp
    # Phase 5 finishing pass (ui): the in-game options menu
    RA2/GOptions.cpp
    RA2/GameDlg.cpp
    RA2/Sounddlg.cpp
    RA2/Gscreen.cpp
    RA2/Hdata.cpp
    RA2/Init.cpp
    RA2/IsometricTileType.cpp
    RA2/Loaddlg.cpp
    RA2/Keyboard.cpp
    RA2/LdPrgMgr.cpp
    RA2/Mainopt.cpp
    RA2/Map.cpp
    RA2/Mouse.cpp
    RA2/Movie.cpp
    RA2/Mschoice.cpp
    RA2/Multiplayer.cpp
    RA2/Netshare.cpp
    RA2/Options.cpp
    RA2/Overlay.cpp
    RA2/Ownrctrl.cpp
    RA2/Ownrdraw.cpp
    RA2/Pcx.cpp
    RA2/Preview.cpp
    RA2/ProgressScreen.cpp
    RA2/Scenario.cpp
    RA2/Scroll.cpp
    RA2/Session.cpp
    RA2/Skirmish.cpp
    RA2/Shell.cpp
    RA2/Startup.cpp
    RA2/Stringtable.cpp
    RA2/Theater.cpp
    RA2/Tactical.cpp
    RA2/Terrain.cpp
    RA2/Smudge.cpp
    RA2/Theme.cpp
    RA2/Tiberium.cpp
    RA2/Crate.cpp  # Phase 5 finishing (skirmish-start): the crates
    RA2/Vocclass.cpp
    RA2/Vox.cpp
    RA2/Matrix3d.cpp
    RA2/Motlib.cpp
    RA2/Voxdraw.cpp
    RA2/Voxel.cpp
    RA2/Voxlib.cpp
    RA2/Voxtest.cpp
    RA2/Winstub.cpp
    RA2/Wwmous.cpp
    RA2/Abstract.cpp
    RA2/Persist.cpp
    RA2/PersistYR.cpp  # Phase 9 m9.4: gamemd.exe's object layouts
    RA2/Saveload.cpp
    RA2/PersistTest.cpp  # Phase 7 test harness (RA2_PERSIST_TEST, RA2_PERSIST_STATE)
    RA2/AbsType.cpp
    RA2/Object.cpp
    RA2/Objdraw.cpp
    RA2/ColorScheme.cpp
    RA2/Techno.cpp
    RA2/Random.cpp
    RA2/Layer.cpp
    RA2/Mission.cpp
    RA2/Foot.cpp
    # m5.2 (movement)
    RA2/FootPath.cpp
    RA2/AStar.cpp
    RA2/MapZones.cpp
    RA2/Locomotion.cpp
    RA2/DriveLocomotion.cpp
    RA2/WalkLocomotion.cpp
    RA2/ShipLocomotion.cpp
    # m5.7-jumpjet
    RA2/JumpjetLocomotion.cpp
    RA2/FlyLocomotion.cpp  # m5.7
    RA2/MapNearby.cpp
    RA2/SpawnTest.cpp  # temporary test harness (RA2_SPAWN_TEST)
    RA2/CampaignPlay.cpp  # campaign pass: the scripted player (RA2_PLAY)
    RA2/MapBridge.cpp  # campaign pass: bridge flags and ZoneConnections
    # ---- m5.7-hover/teleport ----
    RA2/HoverLocomotion.cpp
    RA2/TeleportLocomotion.cpp
    # ---- end ----
    RA2/FootCargo.cpp  # m5.7-transport
    RA2/Unit.cpp
    RA2/Infantry.cpp
    RA2/Building.cpp
    RA2/Aircraft.cpp
    # ---- Phase 5 m5.1: the logic loop, events, missions ----
    RA2/Event.cpp
    RA2/Queue.cpp
    RA2/Logic.cpp
    RA2/Target.cpp
    RA2/Radio.cpp
    RA2/FootMission.cpp
    # ---- end m5.1 ----
    RA2/House.cpp
    # m5.6: triggers, teams, scripts
    RA2/AITriggerType.cpp
    RA2/Script.cpp
    RA2/TAction.cpp
    RA2/TEvent.cpp
    RA2/Tag.cpp
    RA2/TagType.cpp
    RA2/TaskForce.cpp
    RA2/Team.cpp
    RA2/Teamtype.cpp
    RA2/Trigger.cpp
    RA2/Trigtype.cpp
    # m5.6 end
    # m5.5: the skirmish AI
    RA2/HouseAI.cpp
    RA2/Base.cpp
    # m5.5 end
    RA2/Bdata.cpp
    RA2/Udata.cpp
    RA2/Idata.cpp
    RA2/Aadata.cpp
    RA2/Adata.cpp
    RA2/Odata.cpp
    RA2/Tdata.cpp
    RA2/Sdata.cpp
    RA2/LightConvert.cpp
    RA2/Weapon.cpp
    RA2/Warhead.cpp
    RA2/Bbdata.cpp
    RA2/ParticleType.cpp
    RA2/ParticleSystemType.cpp
    RA2/VoxelAnimType.cpp
    RA2/SuperWeaponType.cpp
    RA2/Side.cpp
    RA2/Rules.cpp
    RA2/Gadget.cpp
    RA2/Control.cpp
    RA2/Toggle.cpp
    RA2/Shapebtn.cpp
    RA2/UICmnds.cpp
    RA2/Radar.cpp
    RA2/Power.cpp
    RA2/Sidebar.cpp
    RA2/Tab.cpp
    RA2/Sidetest.cpp
    # m5.3 combat
    RA2/Combat.cpp
    RA2/Anim.cpp
    RA2/Bullet.cpp
    RA2/Particle.cpp  # m5.3 finishing: particle systems
    RA2/LightSource.cpp  # Phase 7: save-game carrier of the light sources
    RA2/Parasite.cpp  # Phase 7: save-game carrier of the parasites
    RA2/Ebolt.cpp  # m5.3 finishing: Tesla bolts, Prism lasers
    # m5.7 rockets (V3, Dreadnought)
    RA2/RocketLocomotion.cpp
    RA2/SpawnManager.cpp
    RA2/SlaveManager.cpp  # Phase 9 m9.3: the slave miner (RA2_YURI only)
    RA2/RocketTest.cpp
    RA2/CaptureManager.cpp  # Phase 7: mind control
    RA2/TechnoYR.cpp  # Phase 9 m9.3: YR combat (RA2_YURI only)
    RA2/PersistTechnoTest.cpp  # m7.2 techno save/load test (RA2_PERSIST_TEST)
    # m5.4 production and economy
    RA2/Factory.cpp
    RA2/Production.cpp
    # m5.8 economy completion
    RA2/UnitHarvest.cpp
    RA2/BuildingDock.cpp
    # m5.9 superweapons, victory and defeat
    RA2/Super.cpp
    RA2/Ion.cpp
    RA2/HouseWin.cpp
    # Phase 7 m7.2: the houses' planning paths (saved by Put_All)
    RA2/WaypointPath.cpp
    RA2/PersistLogicTest.cpp  # port only: RA2_PERSIST_LOGIC round trip
)

# Quoted includes only for game headers (-iquote), so Mac headers never
# resolve to game headers of the same name; the Win32 stand-ins come last.
set(RA2_INCLUDE_OPTIONS
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/RA2"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/WWLib"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Platform"
    "-idirafter;${CMAKE_CURRENT_SOURCE_DIR}/Platform/win32-include")
set_source_files_properties(${RA2_PLATFORM_SOURCES} Platform/sdl.c Platform/colorcheck.c Platform/ra2_autotest.c Platform/ra2_prof.c Platform/ra2_gfxbench.c PROPERTIES
    COMPILE_OPTIONS "${RA2_INCLUDE_OPTIONS};-std=gnu99;-Wall;-Wextra;-Wno-unused-parameter")
# The COM interfaces of DirectDraw and DirectSound are C++.
set_source_files_properties(Platform/ddraw.cpp Platform/dsound.cpp Platform/binkw32.cpp PROPERTIES
    COMPILE_OPTIONS "${RA2_INCLUDE_OPTIONS};-iquote;${CMAKE_CURRENT_SOURCE_DIR}/third_party/bink;-std=gnu++98;-Wall;-Wextra;-Wno-unused-parameter")
# The Bink decoder ported from FFmpeg (LGPL 2.1+, third_party/bink/README.md):
# FFmpeg's files build as they are, without warnings; -O3 on every build
# (decoding speed matters on the G3).
set(RA2_BINK_SOURCES
    third_party/bink/bink.c
    third_party/bink/binkdsp.c
    third_party/bink/binkaudio.c
    third_party/bink/bink_api.c
    third_party/bink/compat/ffcompat.c
)
set_source_files_properties(${RA2_BINK_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-I${CMAKE_CURRENT_SOURCE_DIR}/third_party/bink/compat;-I${CMAKE_CURRENT_SOURCE_DIR}/third_party/bink;-std=gnu99;-O3;-w")
# The game is MSVC 6 C++ (Latin-1 strings, 16-bit wchar_t, exceptions).
set_source_files_properties(${RA2_GAME_SOURCES} ${RA2_WWLIB_SOURCES} PROPERTIES
    COMPILE_OPTIONS "${RA2_INCLUDE_OPTIONS};-std=gnu++98;-fshort-wchar;-finput-charset=ISO-8859-1;-Wall;-Wno-unused-parameter;-Wno-stringop-truncation")

# The voxel library reproduces game.exe's x87 results (Matrix3d.h): no
# fused multiply-adds.
set(RA2_VOXEL_SOURCES RA2/Matrix3d.cpp RA2/Objdraw.cpp RA2/ColorScheme.cpp RA2/Motlib.cpp RA2/Voxdraw.cpp RA2/Voxel.cpp RA2/Voxlib.cpp)
set_property(SOURCE ${RA2_VOXEL_SOURCES} APPEND PROPERTY COMPILE_OPTIONS "-ffp-contract=off")
# m5.3 combat: the game's x87 rounds toward zero (Combat.h Combat_Chop):
# no fused multiply-adds, no compile-time folding that assumes nearest.
set(RA2_COMBAT_SOURCES RA2/Combat.cpp RA2/Anim.cpp RA2/Bullet.cpp RA2/Techno.cpp RA2/Object.cpp
    RA2/Particle.cpp  # m5.3 finishing
    RA2/Unit.cpp RA2/Infantry.cpp RA2/Building.cpp
    RA2/Factory.cpp RA2/Production.cpp RA2/House.cpp  # m5.4: build times, costs, power
    RA2/Tiberium.cpp  # m5.4: the Tiberium growth and spread counts
    # m5.2 movement: the same rounding (the movement AI runs under Combat_Chop)
    RA2/Foot.cpp RA2/FootPath.cpp RA2/AStar.cpp RA2/Locomotion.cpp RA2/DriveLocomotion.cpp
    RA2/WalkLocomotion.cpp RA2/MapZones.cpp RA2/ShipLocomotion.cpp
    RA2/HouseAI.cpp RA2/Base.cpp  # m5.5: the AI's distances and ratios
    RA2/UnitHarvest.cpp RA2/BuildingDock.cpp  # m5.8: the harvest and the credits
    # m5.7-jumpjet
    RA2/JumpjetLocomotion.cpp RA2/MapNearby.cpp
    # m5.7
    RA2/FlyLocomotion.cpp RA2/Aircraft.cpp
    # m5.7 rockets
    RA2/RocketLocomotion.cpp RA2/SpawnManager.cpp RA2/RocketTest.cpp
    RA2/SlaveManager.cpp  # Phase 9 m9.3
    RA2/CaptureManager.cpp  # Phase 7: mind control
    RA2/TechnoYR.cpp  # Phase 9 m9.3
    # ---- m5.7-hover/teleport ----
    RA2/HoverLocomotion.cpp RA2/TeleportLocomotion.cpp RA2/SpawnTest.cpp
    # ---- end ----
    RA2/FootCargo.cpp  # m5.7-transport
    RA2/Super.cpp RA2/Ion.cpp RA2/HouseWin.cpp  # m5.9: the charge clocks, the storm, the nukes
    RA2/Crate.cpp  # Phase 5 finishing (skirmish-start): the crate timers
    )
set_property(SOURCE ${RA2_COMBAT_SOURCES} APPEND PROPERTY COMPILE_OPTIONS "-ffp-contract=off;-frounding-math")

# The Finder icon: the application icon of the user's own game.exe (gamemd.exe)
# (tools/make_icon.py; generated into the build folder, never committed).
set(RA2_ICON_REZ)
if(RA2_INSTALL_DIR AND EXISTS "${RA2_INSTALL_DIR}/${RA2_EXE}")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(RA2_ICON_REZ "${CMAKE_CURRENT_BINARY_DIR}/ra2_icon.r")
    add_custom_command(
        OUTPUT "${RA2_ICON_REZ}"
        COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_icon.py"
                "${RA2_INSTALL_DIR}/${RA2_EXE}" "${RA2_ICON_REZ}" ${RA2_CREATOR}
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_icon.py" "${RA2_INSTALL_DIR}/${RA2_EXE}"
        # The Steam install's folder name has "&" in it.
        VERBATIM)
else()
    message(WARNING "RA2_INSTALL_DIR has no ${RA2_EXE}; the application gets the generic icon")
endif()

add_application(RA2PPC
    ${RA2_PLATFORM_SOURCES}
    Platform/sdl.c
    Platform/colorcheck.c
    Platform/ra2_autotest.c
    Platform/ra2_prof.c
    Platform/ra2_gfxbench.c
    Platform/sdl2_gl_stub.c
    Platform/mac_alloc.cpp
    ${RA2_BINK_SOURCES}
    ${RA2_WWLIB_SOURCES}
    ${RA2_GAME_SOURCES}
    Platform/ra2_mac.r
    ${RA2_ICON_REZ}
    CREATOR ${RA2_CREATOR}
)
if(RA2_ICON_REZ)
    # Rez writes the Finder flags as 0; without kHasBundle the Finder
    # ignores the BNDL and shows the generic application icon.
    add_custom_command(TARGET RA2PPC_APPL POST_BUILD
        COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/set_finder_flags.py"
                "${CMAKE_CURRENT_BINARY_DIR}/RA2PPC.bin" 0x2000)
endif()
set_target_properties(RA2PPC PROPERTIES
    COMPILE_OPTIONS "-O2;-ffunction-sections"
    LINK_FLAGS "-Wl,-gc-sections"
)
target_link_sdl2_classic(RA2PPC)
# HideMenuBar/ShowMenuBar (MenusLib, Mac OS 8.5 and later); the Display
# Manager for display_mode=switch (DisplayLib).
target_link_libraries(RA2PPC MenusLib DisplayLib AppearanceLib)
# QuickDraw 3D RAVE (Phase 8 hardware spike, Platform/ra2_gfxbench.c),
# imported weakly as in Siedler 4 PPC: the universal import library's
# members renamed to "<library>__weak.o", which MakePEF turns into a weak
# import, so Macs without RAVE (and Mac OS 8.6 without QuickDraw 3D) start.
find_library(RA2_RAVE_IMPORT QuickDraw3DRAVELib)
set(RA2_RAVE_WEAK "${CMAKE_CURRENT_BINARY_DIR}/rave-weak/libQuickDraw3DRAVEWeak.a")
add_custom_command(OUTPUT "${RA2_RAVE_WEAK}"
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${CMAKE_CURRENT_BINARY_DIR}/rave-weak"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/rave-weak"
    COMMAND sh -c "cd rave-weak && \"$0\" x \"$1\" && for f in *.o; do mv \"$f\" \"\${f%.o}__weak.o\"; done && \"$0\" rcs libQuickDraw3DRAVEWeak.a *__weak.o"
            "${CMAKE_AR}" "${RA2_RAVE_IMPORT}"
    DEPENDS "${RA2_RAVE_IMPORT}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    VERBATIM)
add_custom_target(RA2RaveWeak DEPENDS "${RA2_RAVE_WEAK}")
add_dependencies(RA2PPC RA2RaveWeak)
target_link_libraries(RA2PPC "${RA2_RAVE_WEAK}")
string(TOUPPER "${RA2_LANGUAGE}" RA2_LANGUAGE_UPPER)
target_compile_definitions(RA2PPC PRIVATE RA2_LANGUAGE_${RA2_LANGUAGE_UPPER}=1)
if(RA2_PROFILE)
    target_compile_definitions(RA2PPC PRIVATE RA2_PROFILE=1)
endif()
if(RA2_DEBUG_BUILD)
    target_compile_definitions(RA2PPC PRIVATE RA2_DEBUG_BUILD=1)
endif()
if(RA2_YURI)
    target_compile_definitions(RA2PPC PRIVATE RA2_YURI=1)
endif()

# "RA2PPC Bundle": the application with the game data beside it, the
# top-level items tools/os9-emu.sh copies to the Mac (RA2_DATA_ITEMS
# there), the port's own files and options.cfg. Built from the user's own
# files; never committed. The large archives are symbolic links into the
# install (ra2.mix alone is 282 MB); hcopy and the FTP upload follow them.
# The stamp .bundle-complete tells os9-emu.sh deploy that the data changed.
set(RA2_DATA_ITEMS ra2.mix language.mix ecache44.mix multi.mix theme.mix maps01.mix maps02.mix movies01.mix movies02.mix ra2.ini ALL01T.sav
    CACHE STRING "Top-level items of the install copied into the bundle")
# Yuri's Revenge reads Red Alert 2's archives too and adds its own
# (gamemd.exe: RA2MD.MIX, LANGMD.MIX, EXPANDMD01.MIX, MAPSMD03.MIX,
# MOVMD03.MIX, MULTIMD.MIX, THEMEMD.MIX); its map packs are *.yro.
set(RA2_YURI_DATA_ITEMS ra2md.mix langmd.mix expandmd01.mix mapsmd03.mix movmd03.mix multimd.mix thememd.mix
    CACHE STRING "Top-level items of the install the Yuri's Revenge bundle adds")
if(RA2_YURI)
    list(APPEND RA2_DATA_ITEMS ${RA2_YURI_DATA_ITEMS})
endif()
if(RA2_INSTALL_DIR)
    set(RA2_BUNDLE_DIR "${CMAKE_CURRENT_BINARY_DIR}/RA2PPC Bundle")
    set(RA2_BUNDLE_STAMP "${RA2_BUNDLE_DIR}/.bundle-complete")
    set(RA2_BUNDLE_COMMANDS)
    set(RA2_BUNDLE_DEPENDS)
    # The multiplayer map packs (*.mmx; the game finds them with
    # FindFirstFile in its folder, Session.cpp).
    file(GLOB RA2_MAP_PACKS RELATIVE "${RA2_INSTALL_DIR}" "${RA2_INSTALL_DIR}/*.mmx" "${RA2_INSTALL_DIR}/*.MMX")
    if(RA2_YURI)
        file(GLOB RA2_YURI_MAP_PACKS RELATIVE "${RA2_INSTALL_DIR}" "${RA2_INSTALL_DIR}/*.yro" "${RA2_INSTALL_DIR}/*.YRO")
        list(APPEND RA2_MAP_PACKS ${RA2_YURI_MAP_PACKS})
    endif()
    # The Steam install spells some items in capitals (MULTI.MIX,
    # MOVIES01.MIX, RA2.INI): an item is found regardless of case, as HFS
    # does, and keeps the list's name in the bundle.
    file(GLOB RA2_INSTALL_FILES RELATIVE "${RA2_INSTALL_DIR}" "${RA2_INSTALL_DIR}/*")
    foreach(item IN LISTS RA2_DATA_ITEMS RA2_MAP_PACKS)
        set(source "${item}")
        if(NOT EXISTS "${RA2_INSTALL_DIR}/${item}")
            string(TOLOWER "${item}" wanted)
            foreach(candidate IN LISTS RA2_INSTALL_FILES)
                string(TOLOWER "${candidate}" lower)
                if(lower STREQUAL wanted)
                    set(source "${candidate}")
                endif()
            endforeach()
        endif()
        if(NOT EXISTS "${RA2_INSTALL_DIR}/${source}")
            message(WARNING "RA2_INSTALL_DIR has no ${item}; the bundle leaves it out")
            continue()
        endif()
        list(APPEND RA2_BUNDLE_COMMANDS
            COMMAND "${CMAKE_COMMAND}" -E remove -f "${RA2_BUNDLE_DIR}/${item}"
            COMMAND "${CMAKE_COMMAND}" -E create_symlink "${RA2_INSTALL_DIR}/${source}" "${RA2_BUNDLE_DIR}/${item}")
        list(APPEND RA2_BUNDLE_DEPENDS "${RA2_INSTALL_DIR}/${source}")
    endforeach()
    add_custom_command(
        OUTPUT "${RA2_BUNDLE_STAMP}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${RA2_BUNDLE_DIR}"
        ${RA2_BUNDLE_COMMANDS}
        COMMAND "${CMAKE_COMMAND}" -E touch "${RA2_BUNDLE_STAMP}"
        DEPENDS ${RA2_BUNDLE_DEPENDS}
        VERBATIM
    )
    # GDI text (tools/make_fonts.py, Liberation Sans, OFL).
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_custom_command(
        OUTPUT "${RA2_BUNDLE_DIR}/RA2Fonts.dat"
        COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_fonts.py" "${RA2_BUNDLE_DIR}/RA2Fonts.dat"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_fonts.py" "${RA2_BUNDLE_STAMP}"
        VERBATIM
    )
    # The Windows mouse pointer from the user's game.exe (Platform/cursor.c).
    add_custom_command(
        OUTPUT "${RA2_BUNDLE_DIR}/RA2Cursors.dat"
        COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_cursors.py"
                "${RA2_INSTALL_DIR}/${RA2_EXE}" "${RA2_BUNDLE_DIR}/RA2Cursors.dat"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_cursors.py" "${RA2_BUNDLE_STAMP}"
        VERBATIM
    )
    # The voxel normal tables from the user's game.exe (RA2/Voxdraw.cpp).
    add_custom_command(
        OUTPUT "${RA2_BUNDLE_DIR}/RA2Voxel.dat"
        COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_voxeldata.py"
                "${RA2_INSTALL_DIR}/${RA2_EXE}" "${RA2_BUNDLE_DIR}/RA2Voxel.dat"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_voxeldata.py" "${RA2_BUNDLE_STAMP}"
        VERBATIM
    )
    # The dialog templates from the user's game.exe (Platform/win32_window.c).
    add_custom_command(
        OUTPUT "${RA2_BUNDLE_DIR}/RA2Resources.dat"
        COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_resources.py"
                "${RA2_INSTALL_DIR}/${RA2_EXE}" "${RA2_BUNDLE_DIR}/RA2Resources.dat"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_resources.py" "${RA2_BUNDLE_STAMP}"
        VERBATIM
    )
    add_custom_target(RA2PPC_BUNDLE ALL
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/RA2PPC.bin" "${RA2_BUNDLE_DIR}/RA2PPC.bin"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/options.cfg" "${RA2_BUNDLE_DIR}/options.cfg"
        DEPENDS "${RA2_BUNDLE_STAMP}" "${RA2_BUNDLE_DIR}/RA2Fonts.dat" "${RA2_BUNDLE_DIR}/RA2Cursors.dat"
                "${RA2_BUNDLE_DIR}/RA2Resources.dat" "${RA2_BUNDLE_DIR}/RA2Voxel.dat" RA2PPC_APPL
        VERBATIM
    )
endif()
