# present: a cross-platform slide-show creation and presentation tool.
#
# Quick start: see README.md. Usually you don't invoke CMake directly; use
# `make build` / `make test`, or open the folder in VS Code. Both drive the
# presets in CMakePresets.json.
cmake_minimum_required(VERSION 3.25)

project(present
    VERSION 0.1.0
    DESCRIPTION "Cross-platform slide-show creation and presentation"
    HOMEPAGE_URL "https://github.com/ChicagoCpp/present"
    LANGUAGES CXX
)

# Developer-local settings (where Qt lives) written by scripts/setup_deps.py.
# Optional: you can instead pass -DCMAKE_PREFIX_PATH=... or set Qt6_DIR.
include("${CMAKE_SOURCE_DIR}/local.cmake" OPTIONAL)

option(PRESENT_BUILD_TESTS "Build the GoogleTest unit tests" ON)
option(PRESENT_WARNINGS_AS_ERRORS "Treat compiler warnings as errors (CI turns this on)" OFF)
option(PRESENT_DEPLOY_QT_ON_BUILD
    "Windows: run windeployqt after each build so the app runs straight from the build tree" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Put every executable in <build>/bin so the app and tests sit side by side
# (on Windows this means they share the Qt DLLs deployed next to them).
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(PresentDependencies)   # Qt, GoogleTest, cpp-httplib
include(PresentChicken)        # CHICKEN Scheme, for the Scheme command palette (optional)
include(PresentWarnings)       # present_enable_warnings(<target>)

# Turns on AUTOMOC/AUTOUIC/AUTORCC and opts into current Qt CMake policies.
qt_standard_project_setup(REQUIRES ${PRESENT_QT_MINIMUM})

add_subdirectory(src/core)     # document model; depends only on QtCore
add_subdirectory(src/remote)   # HTTP + WebSocket server for audience browsers
if(PRESENT_HAS_CHICKEN)
    add_subdirectory(src/scheme) # the Scheme worker: CHICKEN built in
endif()
add_subdirectory(src/capture)  # live screen/window/region mirroring (Qt Multimedia)
add_subdirectory(src/code)     # source code listings: loading, highlighting, layout
add_subdirectory(src/vcam)    # virtual camera: app/camera protocol; Windows camera DLL
add_subdirectory(src/media)    # video playback and microphone + video audio mixing
add_subdirectory(src/app)      # the Qt Widgets + Qt Quick application

if(PRESENT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
