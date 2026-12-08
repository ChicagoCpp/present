# Finds/fetches third-party dependencies. Versions come from dependencies.json
# at the repository root so CMake, scripts/setup_deps.py and CI always agree.

file(READ "${CMAKE_SOURCE_DIR}/dependencies.json" _present_manifest)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/dependencies.json")

function(_present_manifest_get out_var)
    string(JSON _value GET "${_present_manifest}" ${ARGN})
    set(${out_var} "${_value}" PARENT_SCOPE)
endfunction()

# ---------------------------------------------------------------------- Qt
_present_manifest_get(PRESENT_QT_MINIMUM qt minimum)
set(PRESENT_QT_MINIMUM "${PRESENT_QT_MINIMUM}")

_present_manifest_get(_qt_components_json qt components)
string(JSON _count LENGTH "${_qt_components_json}")
math(EXPR _last "${_count} - 1")
set(PRESENT_QT_COMPONENTS "")
foreach(_i RANGE ${_last})
    string(JSON _component GET "${_qt_components_json}" ${_i})
    list(APPEND PRESENT_QT_COMPONENTS ${_component})
endforeach()

find_package(Qt6 ${PRESENT_QT_MINIMUM} COMPONENTS ${PRESENT_QT_COMPONENTS})
if(NOT Qt6_FOUND)
    if(Qt6_DIR AND EXISTS "${Qt6_DIR}/Qt6Config.cmake")
        # Qt itself was found but a component failed to load. On Linux this is
        # almost always a missing system -dev package (e.g. OpenGL headers).
        string(CONCAT _why "Qt was found at ${Qt6_DIR}, but some components failed to load.\n"
                 "Read the 'Could NOT find ...' lines above for the reason. On Linux this\n"
                 "usually means system development packages (OpenGL/EGL headers) are missing.\n")
    else()
        string(CONCAT _why "Qt ${PRESENT_QT_MINIMUM}+ was not found.\n")
    endif()
    message(FATAL_ERROR
        "\n${_why}"
        "Required components: ${PRESENT_QT_COMPONENTS}\n"
        "Run the dependency helper; it explains what is missing and how to fix it:\n"
        "    python3 scripts/setup_deps.py            (check only)\n"
        "    python3 scripts/setup_deps.py --install  (download Qt into ~/Qt)\n"
        "On Windows use `py` instead of `python3`. Then run `make clean` (or delete\n"
        "the build directory) and configure again.\n")
endif()
message(STATUS "Using Qt ${Qt6_VERSION} from ${Qt6_DIR}")

# Optional components: used when this Qt has them. Qt WebEngine (Chromium)
# shows web pages on slides; it's large and not in every Qt, so without it
# present still builds and shows a placeholder with the address instead.
_present_manifest_get(_qt_optional_json qt optional_components)
string(JSON _count LENGTH "${_qt_optional_json}")
math(EXPR _last "${_count} - 1")
set(PRESENT_QT_OPTIONAL_COMPONENTS "")
foreach(_i RANGE ${_last})
    string(JSON _component GET "${_qt_optional_json}" ${_i})
    list(APPEND PRESENT_QT_OPTIONAL_COMPONENTS ${_component})
endforeach()
find_package(Qt6 ${PRESENT_QT_MINIMUM} QUIET OPTIONAL_COMPONENTS ${PRESENT_QT_OPTIONAL_COMPONENTS})
if(TARGET Qt6::WebEngineQuick)
    set(PRESENT_HAS_WEBENGINE ON)
    message(STATUS "Qt WebEngine ${Qt6WebEngineQuick_VERSION}: web pages on slides are live")
else()
    set(PRESENT_HAS_WEBENGINE OFF)
    message(STATUS "Qt WebEngine not found: web pages on slides show a placeholder "
                   "(scripts/setup_deps.py --install adds it)")
endif()
# Qt PDF (PDFium, without the rest of Chromium) draws PDF documents on slides.
if(TARGET Qt6::PdfQuick)
    set(PRESENT_HAS_PDF ON)
    message(STATUS "Qt PDF ${Qt6PdfQuick_VERSION}: PDF documents on slides are shown")
else()
    set(PRESENT_HAS_PDF OFF)
    message(STATUS "Qt PDF not found: PDF documents on slides show a placeholder "
                   "(scripts/setup_deps.py --install adds it)")
endif()

# ---------------------------------------------------------------------- FetchContent deps
include(FetchContent)

macro(_present_fetch name)
    _present_manifest_get(_url fetchcontent ${name} url)
    _present_manifest_get(_sha fetchcontent ${name} sha256)
    # SYSTEM: their headers don't trigger our warnings (or -Werror).
    FetchContent_Declare(${name}
        URL "${_url}"
        URL_HASH SHA256=${_sha}
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SYSTEM
        EXCLUDE_FROM_ALL
    )
endmacro()

# cpp-httplib (MIT): serves the audience viewer page. Header-only; we disable
# the optional TLS/compression backends so the build needs nothing extra.
set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_INSTALL OFF CACHE BOOL "" FORCE)
_present_fetch(cpp-httplib)
FetchContent_MakeAvailable(cpp-httplib)

if(PRESENT_BUILD_TESTS)
    # GoogleTest + GoogleMock (BSD-3).
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)  # match MSVC's default /MD runtime
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    _present_fetch(googletest)
    FetchContent_MakeAvailable(googletest)
endif()
