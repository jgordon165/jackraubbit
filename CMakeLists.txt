cmake_minimum_required(VERSION 3.20)
project(Jackraubbit VERSION 0.1.0 LANGUAGES C CXX)

# The Xbox 360 title ID ("JAZZ"), in one place: the .xex is packed with it,
# and Quit's "back" (platform/xenon/xenon_dashboard.c) knows it's not
# going back to itself.
set(JR_TITLE_ID 4A415A5A)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(JR_TESTS "Build the test suite" ON)
# Folder holding the player's own Jazz Jackrabbit files. When set, the tests
# that need real game data ([data]) run too; CI never has it.
set(JR_DATA "" CACHE PATH "Jazz Jackrabbit data folder for the [data] tests")

# One static MSVC runtime for everything (SDL, Lua, libxmp and the engine),
# so releases need no Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)

# ---- Xbox 360 ------------------------------------------------------------------
# -DCMAKE_TOOLCHAIN_FILE=platform/xenon/toolchain.cmake builds for the console
# with LibXenon (jackraubbit.elf32, run from XeLL). -DCMAKE_TOOLCHAIN_FILE=<xsdk>/
# cmake/xsdk.cmake (openpak/x360-sdk, which sets XSDK) builds a normal title:
# jackraubbit.xex. -DJR_XENON_SIM=ON builds the same SDL and layout on a PC,
# to test them without a console (platform/xenon/xenon_platform_sim.c).
option(JR_XENON_SIM "Build the Xbox 360's SDL and layout on a PC, for testing" OFF)
if(JR_XENON_TARGET OR JR_XENON_SIM OR XSDK)
    set(JR_XENON ON)
    set(JR_TESTS OFF CACHE BOOL "" FORCE)
else()
    set(JR_XENON OFF)
endif()

# ---- SDL2 (static) ---------------------------------------------------------
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON  CACHE BOOL "" FORCE)
set(SDL_TEST   OFF CACHE BOOL "" FORCE)
if(JR_XENON)
    # Only SDL's sources: platform/xenon/sdl2_xenon.cmake builds them with the
    # Xbox 360 drivers.
    FetchContent_Declare(SDL2
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        release-2.30.9
        GIT_SHALLOW    TRUE
        SOURCE_SUBDIR  sources-only)
    FetchContent_MakeAvailable(SDL2)
    set(SDL2_SRC ${sdl2_SOURCE_DIR})
    include(platform/xenon/sdl2_xenon.cmake)
else()
    FetchContent_Declare(SDL2
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        release-2.30.9
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(SDL2)
endif()
if(XSDK)
    # newlib's <limits.h> leaves LLONG_MAX out of C++ here, and Lua then refuses
    # 64-bit integers (luaconf.h); C sees it, so give C++ the same (as
    # platform/xenon/toolchain.cmake does for LibXenon).
    add_compile_definitions(
        $<$<COMPILE_LANGUAGE:CXX>:LLONG_MAX=__LONG_LONG_MAX__>
        "$<$<COMPILE_LANGUAGE:CXX>:LLONG_MIN=(-__LONG_LONG_MAX__-1LL)>"
        "$<$<COMPILE_LANGUAGE:CXX>:ULLONG_MAX=(__LONG_LONG_MAX__*2ULL+1ULL)>")
endif()

# ---- Lua 5.4 (built from source; upstream has no CMake) ---------------------
FetchContent_Declare(lua
    GIT_REPOSITORY https://github.com/lua/lua.git
    GIT_TAG        v5.4.7
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(lua)

file(GLOB LUA_SOURCES ${lua_SOURCE_DIR}/*.c)
list(FILTER LUA_SOURCES EXCLUDE REGEX ".*/(lua|luac|onelua|ltests)\\.c$")
add_library(lua_static STATIC ${LUA_SOURCES})
target_include_directories(lua_static PUBLIC ${lua_SOURCE_DIR})
set_target_properties(lua_static PROPERTIES LINKER_LANGUAGE C)
if(UNIX AND NOT APPLE)
    target_compile_definitions(lua_static PRIVATE LUA_USE_LINUX)
    target_link_libraries(lua_static PUBLIC m dl)
elseif(APPLE)
    target_compile_definitions(lua_static PRIVATE LUA_USE_MACOSX)
endif()

# ---- libxmp (MIT): plays the PSM songs -----------------------------------------
# Only its sources are fetched (SOURCE_SUBDIR points at a folder with no
# CMakeLists.txt) and built here as one static library: libxmp's own CMake
# runs configure checks that a cross toolchain (the Xbox 360) can't. The
# archive depackers and ProWizard converters aren't needed: songs are read
# from memory, as they are.
FetchContent_Declare(libxmp
    URL            https://github.com/libxmp/libxmp/archive/refs/tags/libxmp-4.6.3.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR  sources-only)
FetchContent_MakeAvailable(libxmp)
include(${libxmp_SOURCE_DIR}/cmake/libxmp-sources.cmake)
list(TRANSFORM LIBXMP_SRC_LIST PREPEND ${libxmp_SOURCE_DIR}/)
add_library(xmp_static STATIC ${LIBXMP_SRC_LIST})
target_include_directories(xmp_static PUBLIC ${libxmp_SOURCE_DIR}/include)
target_compile_definitions(xmp_static PUBLIC LIBXMP_STATIC
    PRIVATE LIBXMP_NO_DEPACKERS LIBXMP_NO_PROWIZARD $<IF:$<C_COMPILER_ID:MSVC>,_USE_MATH_DEFINES,_REENTRANT>)
target_compile_options(xmp_static PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/W0,-w>)   # third-party code
if(UNIX)
    target_link_libraries(xmp_static PUBLIC m)
endif()

function(jr_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

# ---- Formats: no SDL, no Lua, so tools and tests can use them alone ---------
add_library(jr_formats STATIC
    src/formats/reader.cpp
    src/formats/jazz.cpp
    src/formats/scene.cpp
    src/formats/datadir.cpp
    src/formats/fsx.cpp)
target_include_directories(jr_formats PUBLIC src)
jr_warnings(jr_formats)

# ---- Music: no SDL, so the tests can render it ---------------------------------
add_library(jr_music STATIC src/music.cpp)
target_include_directories(jr_music PUBLIC src)
target_link_libraries(jr_music PUBLIC xmp_static)
jr_warnings(jr_music)

# ---- The game -----------------------------------------------------------------
add_executable(jackraubbit WIN32
    src/main.cpp
    src/video.cpp
    src/audio.cpp
    src/input.cpp
    src/lua_api.cpp)
target_link_libraries(jackraubbit PRIVATE jr_formats jr_music lua_static SDL2::SDL2-static)
if(TARGET SDL2::SDL2main)
    target_link_libraries(jackraubbit PRIVATE SDL2::SDL2main)
endif()
if(JR_XENON)
    # Paths and controls laid out for the console (src/main.cpp, lua_api.cpp).
    target_compile_definitions(jackraubbit PRIVATE JR_XENON_LAYOUT=1)
    if(XSDK)
        # stderr already goes to xsdk's log (jackraubbit.log, named after the .xex).
        target_compile_definitions(jackraubbit PRIVATE JR_XSDK=1)
    endif()
    target_include_directories(jackraubbit PRIVATE ${CMAKE_SOURCE_DIR}/platform/xenon)
endif()
if(JR_XENON_TARGET)
    # LibXenon and its FAT driver, then the .elf32 that XeLL loads.
    target_link_libraries(jackraubbit PRIVATE -Wl,--start-group fat xenon m c stdc++ -Wl,--end-group)
    set_target_properties(jackraubbit PROPERTIES SUFFIX ".elf")
    add_custom_command(TARGET jackraubbit POST_BUILD
        COMMAND ${XENON_OBJCOPY} -O elf32-powerpc --adjust-vma 0x80000000
                $<TARGET_FILE:jackraubbit> $<TARGET_FILE_DIR:jackraubbit>/jackraubbit.elf32
        COMMENT "jackraubbit.elf32 for XeLL")
endif()
if(XSDK)
    # A normal title: xsdk links its start-up and library, then packs jackraubbit.xex.
    xsdk_add_xex(jackraubbit)
    # Jackraubbit's own title ID (JR_TITLE_ID, at the top), so Aurora keeps its
    # art and settings apart from other xsdk titles (xsdk's default ID is
    # shared by all of them). Packs jackraubbit.xex again after xsdk_add_xex's packing.
    add_custom_command(TARGET jackraubbit POST_BUILD
        COMMAND python3 "${XSDK_ROOT}/tools/elf2xex.py" --title-id ${JR_TITLE_ID}
                "$<TARGET_FILE:jackraubbit>" "$<TARGET_FILE_DIR:jackraubbit>/jackraubbit.xex"
        VERBATIM)
endif()
jr_warnings(jackraubbit)
if(WIN32)
    target_sources(jackraubbit PRIVATE src/jackraubbit.rc)   # the icon, assets/jackraubbit.ico
endif()
target_compile_definitions(jackraubbit PRIVATE JR_VERSION="${PROJECT_VERSION}")

# Lua scripts sit next to the executable (scripts/), so the game can be
# modified without a rebuild. Copied on every build, not just when the
# executable relinks, so a Lua-only change always reaches the build folder.
add_custom_target(jr_scripts ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/scripts $<TARGET_FILE_DIR:jackraubbit>/scripts
    COMMENT "Copying Lua scripts")
add_dependencies(jr_scripts jackraubbit)

# ---- jackraubbit-tool: look inside the data files, dump them as pictures ------
if(NOT JR_XENON)
    add_executable(jackraubbit-tool src/tools/jjtool.cpp)
    target_link_libraries(jackraubbit-tool PRIVATE jr_formats)
    jr_warnings(jackraubbit-tool)
endif()

# ---- Tests ----------------------------------------------------------------------
if(JR_TESTS)
    enable_testing()
    add_executable(jr_tests tests/test_formats.cpp)
    target_link_libraries(jr_tests PRIVATE jr_formats jr_music)
    target_include_directories(jr_tests PRIVATE ${CMAKE_SOURCE_DIR}/platform/xenon)   # xex_header.h
    jr_warnings(jr_tests)
    add_test(NAME formats COMMAND jr_tests)
    if(JR_DATA)
        add_test(NAME formats_data COMMAND jr_tests --data ${JR_DATA})
        add_test(NAME boot_data COMMAND jackraubbit --headless 600 --data ${JR_DATA})
        add_test(NAME play_data COMMAND jackraubbit --headless 900 --autoplay --level LEVEL0.000 --data ${JR_DATA})
        set_tests_properties(boot_data play_data PROPERTIES
            ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
    endif()
    # Boots the engine with no game data: it must reach the no-data screen,
    # run the Lua self-tests and exit cleanly.
    add_test(NAME boot_nodata COMMAND jackraubbit --headless 30 --data ${CMAKE_BINARY_DIR}/_nodata)
    add_test(NAME lua_selftest COMMAND jackraubbit --selftest)
    set_tests_properties(boot_nodata lua_selftest PROPERTIES
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
endif()

if(NOT JR_XENON)
    install(TARGETS jackraubbit jackraubbit-tool RUNTIME DESTINATION .)
endif()
install(DIRECTORY scripts DESTINATION .)
install(FILES README.md DESTINATION .)
# The icon beside the executable too, for shortcuts that name an icon file
# (and Progman31lua's Games group, which shows a shortcut's icon).
install(FILES assets/jackraubbit.ico DESTINATION .)
