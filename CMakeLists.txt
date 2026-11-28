cmake_minimum_required(VERSION 3.21)
project(metalslug VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# The neogeorecomp toolkit: the submodule, or a checkout next to this repo.
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/neogeorecomp/CMakeLists.txt)
    set(ng_default ${CMAKE_CURRENT_SOURCE_DIR}/neogeorecomp)
else()
    set(ng_default ${CMAKE_CURRENT_SOURCE_DIR}/../neogeorecomp)
endif()
set(NEOGEORECOMP_DIR ${ng_default} CACHE PATH "neogeorecomp checkout")
add_subdirectory(${NEOGEORECOMP_DIR} neogeorecomp_build)

# Your ROM files (MAME set "mslug" plus the "neogeo" system ROMs, unzipped).
# Without it the player builds interpreter-only.
set(MSLUG_ROM_DIR "" CACHE PATH "Directory with your Metal Slug and Neo Geo BIOS ROM files")
# Optional: entry points a previous run found at runtime (--dump-misses).
set(MSLUG_ENTRIES "${CMAKE_BINARY_DIR}/entries.txt" CACHE FILEPATH "Extra entry points for the recompiler")


# Stage 1: the generator. A cross build (the 3DS) cannot run it: MSLUG_GEN_DIR names the
# generated C of a native build instead (build/generated).
set(MSLUG_GEN_DIR "" CACHE PATH "Generated C from a native build (cross builds)")
if(NOT NINTENDO_3DS)
add_executable(mslug_recomp src/recomp_main.c src/game.c)
target_link_libraries(mslug_recomp PRIVATE m68krecomp_core)
target_include_directories(mslug_recomp PRIVATE src)
endif()

# Stage 2: the player, with the generated C when ROMs are available.
set(GAME_SOURCES src/main.c)
set(GEN_DIR ${CMAKE_BINARY_DIR}/generated)
if(MSLUG_GEN_DIR)
    set(GEN_DIR ${MSLUG_GEN_DIR})
endif()
set(GEN_FILES 16)
if(MSLUG_ROM_DIR)
    set(GEN_SOURCES ${GEN_DIR}/recomp_table.c)
    math(EXPR last "${GEN_FILES} - 1")
    foreach(i RANGE ${last})
        if(i LESS 10)
            list(APPEND GEN_SOURCES ${GEN_DIR}/recomp_0${i}.c)
        else()
            list(APPEND GEN_SOURCES ${GEN_DIR}/recomp_${i}.c)
        endif()
    endforeach()
    # The entry list starts empty; the `profile` target fills it from a
    # scripted play session and the next build regenerates with it.
    if(NOT EXISTS ${MSLUG_ENTRIES})
        file(WRITE ${MSLUG_ENTRIES} "")
    endif()
    file(MAKE_DIRECTORY ${GEN_DIR})
    if(NOT MSLUG_GEN_DIR)
    add_custom_command(
        OUTPUT ${GEN_SOURCES} ${GEN_DIR}/recomp_common.h
        COMMAND mslug_recomp --rom-path ${MSLUG_ROM_DIR} --out ${GEN_DIR} --files ${GEN_FILES}
                --entries ${MSLUG_ENTRIES}
        DEPENDS mslug_recomp ${MSLUG_ENTRIES}
        COMMENT "Recompiling Metal Slug from ${MSLUG_ROM_DIR}")
    endif()
    list(APPEND GAME_SOURCES ${GEN_SOURCES})
endif()

add_executable(metalslug ${GAME_SOURCES} src/game.c)
target_link_libraries(metalslug PRIVATE neogeorecomp)
target_include_directories(metalslug PRIVATE src ${GEN_DIR})
if(MSLUG_ROM_DIR)
    # Optional: play the soak script and record the entry points that only
    # show up at runtime (computed jumps into unrolled code), then rebuild.
    add_custom_target(profile
        COMMAND metalslug --headless --rom-path ${MSLUG_ROM_DIR} --frames 6000 --dump-misses ${MSLUG_ENTRIES}
        COMMAND metalslug --headless --rom-path ${MSLUG_ROM_DIR} --frames 19000
                --input ${CMAKE_CURRENT_SOURCE_DIR}/tests/play_long.txt --dump-misses ${MSLUG_ENTRIES}
        DEPENDS metalslug
        COMMENT "Profiling a scripted session for runtime-only entry points")
    target_compile_definitions(metalslug PRIVATE MSLUG_HAVE_RECOMP)
    if(MSVC)
        # Generated routines are large; /bigobj lifts the section limit.
        set_source_files_properties(${GEN_SOURCES} PROPERTIES COMPILE_OPTIONS "/bigobj")
    endif()
endif()
if(MSVC)
    target_compile_definitions(metalslug PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_definitions(mslug_recomp PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Ship the SDL2 DLL (when the window is built) next to the executable.
if(WIN32 AND TARGET SDL2::SDL2)
    add_custom_command(TARGET metalslug POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:metalslug> $<TARGET_FILE_DIR:metalslug>
        COMMAND_EXPAND_LISTS)
endif()

# The 3DS (devkitARM's 3DS.cmake). After a native build has generated the C:
#   cmake -B build-3ds -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/3DS.cmake -DCMAKE_BUILD_TYPE=Release
#         -DMSLUG_ROM_DIR=roms -DMSLUG_GEN_DIR=build/generated
#         -DNG_MUSASHI_GEN=build/neogeorecomp_build/musashi_gen
# Copy build-3ds/metalslug.3dsx to sdmc:/3ds/metalslug/ with the ROM files in roms/ beside it.
if(NINTENDO_3DS)
    if(MSLUG_ROM_DIR)
        set_source_files_properties(${GEN_SOURCES} PROPERTIES COMPILE_OPTIONS "-w;-fno-strict-aliasing;-fwrapv")
    endif()
    ctr_generate_smdh(metalslug.smdh NAME "Metal Slug" DESCRIPTION "Nazca, 1996; recompiled" AUTHOR "neogeorecomp")
    ctr_create_3dsx(metalslug SMDH metalslug.smdh)
endif()
