# Android build of Call to Power II (overhaul): SDL2, SDL2_image,
# SDL2_mixer, libtiff, freetype 1.3.1, anet and the game itself as the
# shared library "main" that SDL's Java activity loads; the map generators
# as their own libraries, loaded with dlopen as on Linux.
#
# The SDL sources are not in the repository: CTP2_ANDROID_DEPS (gradle
# property or environment variable, default D:/Android/deps) is the folder
# with SDL2-2.30.12, SDL2_image-2.8.8 and SDL2_mixer-2.8.1 (android/README.md).

cmake_minimum_required(VERSION 3.18)
project(ctp2android C CXX)

get_filename_component(CTP2_CODE "${CMAKE_CURRENT_SOURCE_DIR}/../../../ctp2_code" ABSOLUTE)
if(NOT CTP2_ANDROID_DEPS)
    if(DEFINED ENV{CTP2_ANDROID_DEPS})
        set(CTP2_ANDROID_DEPS "$ENV{CTP2_ANDROID_DEPS}")
    else()
        set(CTP2_ANDROID_DEPS "D:/Android/deps")
    endif()
endif()

# --- SDL2 and its libraries ------------------------------------------------

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(${CTP2_ANDROID_DEPS}/SDL2-2.30.12 SDL2)

set(SDL2IMAGE_VENDORED ON CACHE BOOL "" FORCE)
set(SDL2IMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2IMAGE_DEPS_SHARED OFF CACHE BOOL "" FORCE)
foreach(fmt AVIF JXL TIF WEBP JPG)
    set(SDL2IMAGE_${fmt} OFF CACHE BOOL "" FORCE)
endforeach()
set(SDL2IMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
add_subdirectory(${CTP2_ANDROID_DEPS}/SDL2_image-2.8.8 SDL2_image)

# Music is Ogg Vorbis (stb_vorbis), sounds are WAV.
set(SDL2MIXER_VENDORED ON CACHE BOOL "" FORCE)
set(SDL2MIXER_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_DEPS_SHARED OFF CACHE BOOL "" FORCE)
foreach(fmt FLAC MOD MIDI OPUS MP3 WAVPACK GME)
    set(SDL2MIXER_${fmt} OFF CACHE BOOL "" FORCE)
endforeach()
set(SDL2MIXER_VORBIS STB CACHE STRING "" FORCE)
add_subdirectory(${CTP2_ANDROID_DEPS}/SDL2_mixer-2.8.1 SDL2_mixer)

# The game includes <SDL2/SDL_mixer.h> and the like (Linux layout): a folder
# SDL2/ with the three libraries' public headers.
set(SDL_SHIM ${CMAKE_CURRENT_BINARY_DIR}/sdl2shim)
file(GLOB _sdl_headers
    ${CTP2_ANDROID_DEPS}/SDL2-2.30.12/include/*.h
    ${CTP2_ANDROID_DEPS}/SDL2_image-2.8.8/include/SDL_image.h
    ${CTP2_ANDROID_DEPS}/SDL2_mixer-2.8.1/include/SDL_mixer.h)
file(COPY ${_sdl_headers} DESTINATION ${SDL_SHIM}/SDL2)

# --- libtiff (bundled) -------------------------------------------------------

set(tiff-tools OFF CACHE BOOL "" FORCE)
set(tiff-tests OFF CACHE BOOL "" FORCE)
set(tiff-contrib OFF CACHE BOOL "" FORCE)
set(tiff-docs OFF CACHE BOOL "" FORCE)
foreach(opt jpeg old-jpeg jbig lerc lzma zstd webp libdeflate pixarlog cxx)
    set(${opt} OFF CACHE BOOL "" FORCE)
endforeach()
set(BUILD_SHARED_LIBS OFF)
add_subdirectory(${CTP2_CODE}/libs/tiff-4.7.0 tiff)

# --- freetype 1.3.1 (bundled; one source file includes the others) ---------

add_library(ttf STATIC ${CTP2_CODE}/libs/freetype-1.3.1/lib/arch/unix/freetype.c)
target_include_directories(ttf PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/config
    ${CTP2_CODE}/libs/freetype-1.3.1/lib/arch/unix
    ${CTP2_CODE}/libs/freetype-1.3.1/lib
    ${CTP2_CODE}/libs/freetype-1.3.1/lib/extend)
target_compile_options(ttf PRIVATE -w)

# --- anet (bundled network library, its Linux build) ------------------------

set(ANET ${CTP2_CODE}/libs/anet)
add_library(dp2 STATIC
    ${ANET}/src/linux/uudp/uudps.c ${ANET}/src/dp/dictset.c ${ANET}/demo/utils/logpkt.c
    ${ANET}/src/dp/dp2.c ${ANET}/src/linux/dp/dpmem.c ${ANET}/src/linux/dp/dpdll.c
    ${ANET}/src/dp/dynatab.c ${ANET}/src/dp/assoctab.c ${ANET}/src/dp/dprint.c
    ${ANET}/src/dp/q.c ${ANET}/src/dp/ini.c ${ANET}/src/dp/dpuser.c ${ANET}/src/dp/dpio.c
    ${ANET}/src/dp/hkeytab.c ${ANET}/src/dp/dptab.c ${ANET}/demo/utils/dpcrc32.c
    ${ANET}/src/dp/delay.c ${ANET}/src/dp/enumsrv2.c ${ANET}/src/linux/dp/enumapp.c
    ${ANET}/src/linux/dp/launchap.c ${ANET}/src/dp/dpexcept.c ${ANET}/src/aeh/aeh.c
    ${ANET}/src/aeh/aehmap.c ${ANET}/src/aeh/aehlog.c ${ANET}/src/dp/dpprivy.c
    ${ANET}/src/dp/dpscore.c ${ANET}/src/dp/deltas.c ${ANET}/src/tca/tserv.c
    ${ANET}/src/tca/tserva.c ${ANET}/src/tca/tca.c ${ANET}/src/tca/tcapw.c
    ${ANET}/src/tca/crypttab.c ${ANET}/src/score/scorerep.c ${ANET}/demo/utils/mywcs.c
    ${ANET}/src/3rdparty/md5/md5c.c ${ANET}/src/3rdparty/d3des/d3des.c
    ${ANET}/src/dp/dpshutdn.c ${ANET}/src/dp/launchparams.c)
target_include_directories(dp2 PRIVATE
    ${ANET}/src/linux/dp ${ANET}/src ${ANET}/h ${ANET}/src/aeh ${ANET}/demo/utils
    ${ANET}/src/3rdparty/d3des ${ANET}/src/3rdparty/md5)
target_compile_definitions(dp2 PRIVATE __clock_t=clock_t UNIX cdecl= __NO_ANONYMOUS_UNIONS__
    "PACK=__attribute__((packed))" strnicmp=strncasecmp stricmp=strcasecmp dp_ANET2 COMM_INST)
target_compile_options(dp2 PRIVATE -w)

# --- the game ----------------------------------------------------------------

include(${CMAKE_CURRENT_SOURCE_DIR}/sources.cmake)

# The real SDL headers come first: robot/aibackdoor has an old SDL_endian.h
# that would otherwise be found (and gets the byte order wrong on ARM).
set(CTP2_INCLUDES
    ${CTP2_ANDROID_DEPS}/SDL2-2.30.12/include
    ${SDL_SHIM}
    ${CMAKE_CURRENT_SOURCE_DIR}/config
    ${CTP2_CODE}/os/nowin32
    ${CTP2_CODE}
    ${CTP2_CODE}/os/include
    ${CTP2_CODE}/ctp ${CTP2_CODE}/ctp/ctp2_utils ${CTP2_CODE}/ctp/ctp2_rsrc ${CTP2_CODE}/ctp/debugtools
    ${CTP2_CODE}/libs/freetype-1.3.1/lib ${CTP2_CODE}/libs/freetype-1.3.1/lib/extend
    ${CTP2_CODE}/ui/interface ${CTP2_CODE}/ui/netshell
    ${CTP2_CODE}/robot/utility ${CTP2_CODE}/robot/pathing ${CTP2_CODE}/robot/aibackdoor
    ${CTP2_CODE}/gfx/spritesys ${CTP2_CODE}/gfx/tilesys ${CTP2_CODE}/gfx/gfx_utils
    ${CTP2_CODE}/gs/database ${CTP2_CODE}/gs/fileio ${CTP2_CODE}/gs/gameobj
    ${CTP2_CODE}/gs/utility ${CTP2_CODE}/gs/world
    ${CTP2_CODE}/net/io ${CTP2_CODE}/net/general
    ${CTP2_CODE}/ui/aui_utils ${CTP2_CODE}/ui/aui_sdl ${CTP2_CODE}/ui/aui_directx
    ${CTP2_CODE}/ui/aui_ctp2 ${CTP2_CODE}/ui/aui_common
    ${CTP2_CODE}/libs/tiff-4.7.0/libtiff ${CMAKE_CURRENT_BINARY_DIR}/tiff/libtiff
    ${ANET}/h
    ${CTP2_CODE}/mm ${CTP2_CODE}/robotcom/backdoor
    ${CTP2_CODE}/gs/slic ${CTP2_CODE}/gfx/layers ${CTP2_CODE}/mapgen
    ${CTP2_CODE}/ui/freetype ${CTP2_CODE}/sound
    ${CTP2_CODE}/GameWatch/gamewatch ${CTP2_CODE}/GameWatch/gwciv
    ${CTP2_CODE}/ctp/fingerprint ${CTP2_CODE}/ui/slic_debug ${CTP2_CODE}/gs/outcom
    ${CTP2_CODE}/ui/ldl ${CTP2_CODE}/gs/events ${CTP2_CODE}/gs/newdb
    ${CTP2_CODE}/ai/diplomacy ${CTP2_CODE}/ai/mapanalysis
    ${CTP2_CODE}/ai/strategy/scheduler ${CTP2_CODE}/ai/strategy/agents
    ${CTP2_CODE}/ai/strategy/goals ${CTP2_CODE}/ai/strategy/squads
    ${CTP2_CODE}/ai ${CTP2_CODE}/ai/CityManagement)

set(CTP2_DEFINES HAVE_CONFIG_H _LIBCPP_ENABLE_CXX17_REMOVED_UNARY_BINARY_FUNCTION)
# -fsigned-char: a plain char is signed on the PC and unsigned on ARM; the
# game's code was written for the PC.
set(CTP2_CXX_FLAGS -fpermissive -fms-extensions -fexceptions -frtti -fsigned-char
    -include ${CMAKE_CURRENT_SOURCE_DIR}/config/android_compat.h
    -Wno-everything)

# Android only (not in the Makefile.am files): touch screen input, play by text.
list(APPEND CTP2_SOURCES ${CTP2_CODE}/ui/aui_sdl/aui_sdltouch.cpp)
list(APPEND CTP2_SOURCES ${CTP2_CODE}/ctp/android_turns.cpp)
add_library(main SHARED ${CTP2_SOURCES})
target_include_directories(main PRIVATE ${CTP2_INCLUDES})
target_compile_definitions(main PRIVATE ${CTP2_DEFINES})
target_compile_options(main PRIVATE ${CTP2_CXX_FLAGS})
# The generated parsers (slic, ldl) each define yystacksize as a C tentative
# definition; MSVC and old gcc merge those, clang needs -fcommon.
target_compile_options(main PRIVATE $<$<COMPILE_LANGUAGE:C>:-fcommon>)
set_target_properties(main PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_link_libraries(main PRIVATE SDL2::SDL2 SDL2_image::SDL2_image SDL2_mixer::SDL2_mixer
    tiff ttf dp2 z dl log android m)

# --- map generator plugins (dlopen) -----------------------------------------

function(ctp2_mapgen name)
    add_library(${name} SHARED ${ARGN})
    target_include_directories(${name} PRIVATE ${CTP2_INCLUDES})
    target_compile_definitions(${name} PRIVATE ${CTP2_DEFINES})
    target_compile_options(${name} PRIVATE ${CTP2_CXX_FLAGS})
endfunction()
ctp2_mapgen(crater ${CTP2_CODE}/mapgen/Crater.cpp)
ctp2_mapgen(fault ${CTP2_CODE}/mapgen/FaultGen.cpp)
ctp2_mapgen(geometric ${CTP2_CODE}/mapgen/Geometric.cpp ${CTP2_CODE}/mapgen/FaultGen.cpp)
target_compile_definitions(geometric PRIVATE GEOMETRIC)
ctp2_mapgen(plasma2 ${CTP2_CODE}/mapgen/PlasmaGen2.cpp)
