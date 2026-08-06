cmake_minimum_required(VERSION 3.16)
project(Rpa7z LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)

set(MINIZ_DIR ${CMAKE_SOURCE_DIR}/third_party/miniz)

# --- Version, for the DLL's VERSIONINFO resource ----------------------------
# RPA7Z_VERSION is a display string, e.g. from `git describe` (docker/build.sh
# passes it as -DRPA7Z_VERSION=...); it doesn't have to be a clean X.Y.Z. The
# VERSIONINFO resource's numeric FILEVERSION/PRODUCTVERSION fields do have to
# be plain integers, so pull out up to the first three, defaulting to 0.
if (NOT DEFINED RPA7Z_VERSION)
    set(RPA7Z_VERSION "0.0.0-dev")
endif()
string(REGEX MATCH "^v?([0-9]+)\\.([0-9]+)\\.([0-9]+)" RPA7Z_VERSION_MATCH "${RPA7Z_VERSION}")
if (RPA7Z_VERSION_MATCH)
    set(RPA7Z_VER_MAJOR "${CMAKE_MATCH_1}")
    set(RPA7Z_VER_MINOR "${CMAKE_MATCH_2}")
    set(RPA7Z_VER_PATCH "${CMAKE_MATCH_3}")
else()
    set(RPA7Z_VER_MAJOR 0)
    set(RPA7Z_VER_MINOR 0)
    set(RPA7Z_VER_PATCH 0)
endif()

# --- Vendored tinfl (zlib-header-aware inflate only) ------------------------
add_library(tinfl OBJECT ${MINIZ_DIR}/miniz_tinfl.c)
target_include_directories(tinfl PRIVATE ${MINIZ_DIR})
target_compile_definitions(tinfl PRIVATE
    MINIZ_NO_ARCHIVE_APIS
    MINIZ_NO_ARCHIVE_WRITING_APIS
    MINIZ_NO_DEFLATE_APIS
    MINIZ_NO_ZLIB_APIS
)

# --- Portable core: pickle decoder + RPA index/entry parsing ----------------
# No Windows/COM dependency -- builds and is unit-testable with the host
# compiler even when cross-compiling the plugin itself for Windows.
add_library(rpacore OBJECT
    src/Pickle.cpp
    src/RpaArchive.cpp
)
target_link_libraries(rpacore PRIVATE tinfl)

# --- The 7-Zip plugin DLL itself (Windows only) -----------------------------
if (WIN32)
    enable_language(RC)
    add_library(Rpa7z MODULE
        src/DllMain.cpp
        src/DllExports.cpp
        src/Guids.cpp
        src/ArchiveHandler.cpp
        src/Rpa7z.def
        src/Rpa7z.rc
    )
    target_include_directories(Rpa7z PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_compile_definitions(Rpa7z PRIVATE
        RPA7Z_VER_MAJOR=${RPA7Z_VER_MAJOR}
        RPA7Z_VER_MINOR=${RPA7Z_VER_MINOR}
        RPA7Z_VER_PATCH=${RPA7Z_VER_PATCH}
    )
    target_link_libraries(Rpa7z PRIVATE rpacore tinfl oleaut32 ole32)
    set_target_properties(Rpa7z PROPERTIES PREFIX "" OUTPUT_NAME "Rpa7z" SUFFIX ".dll")

    # Statically link the mingw runtime (libgcc/libstdc++/winpthread) so the
    # DLL has no external dependencies beyond what every Windows install
    # already has -- it can just be dropped into 7-Zip's Formats/ folder.
    # -s strips symbols: no debugger will ever attach to this DLL in place,
    # and it roughly triples the size (~750KB unstripped vs ~250KB stripped).
    target_link_options(Rpa7z PRIVATE -static -static-libgcc -static-libstdc++ -s)
endif()

# --- Native unit/integration tests (host compiler, any platform) -----------
# These exercise the portable core directly against real fixtures generated
# by Python (mirroring Ren'Py's own archiver algorithm), independent of
# whether the Windows DLL itself can be built or run here.
if (NOT CMAKE_CROSSCOMPILING)
    find_package(Python3 COMPONENTS Interpreter)
    if (Python3_FOUND)
        enable_testing()

        set(FIXTURES_DIR ${CMAKE_BINARY_DIR}/rpa_fixtures)
        add_custom_command(
            OUTPUT ${FIXTURES_DIR}/manifest.txt
            COMMAND ${CMAKE_COMMAND} -E make_directory ${FIXTURES_DIR}
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/gen_fixtures.py ${FIXTURES_DIR}
            DEPENDS ${CMAKE_SOURCE_DIR}/tests/gen_fixtures.py
            COMMENT "Generating RPA test fixtures"
        )
        add_custom_target(rpa_fixtures DEPENDS ${FIXTURES_DIR}/manifest.txt)

        add_executable(RpaTests tests/test_rpa.cpp)
        target_link_libraries(RpaTests PRIVATE rpacore tinfl)
        add_dependencies(RpaTests rpa_fixtures)

        add_test(NAME RpaArchiveTests COMMAND RpaTests ${FIXTURES_DIR})
    else()
        message(STATUS "Python3 not found -- skipping RpaTests (native pickle/RPA parser tests)")
    endif()
endif()
