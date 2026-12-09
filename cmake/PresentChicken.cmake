# Finds CHICKEN Scheme, for the editor's Scheme command palette (Options >
# Run Scheme Code, Cmd/Ctrl+Shift+P).
#
# CHICKEN is optional and found the usual way: the chicken.h header and the
# libchicken library from the CHICKEN install (Homebrew, apt, MSYS2, or built
# from source). Nothing is downloaded. When it's missing the feature is simply
# off, as Qt WebEngine and Qt PDF are (see PresentDependencies.cmake).
#
# Present doesn't link libchicken itself. src/scheme/worker.cpp, a small
# program with CHICKEN built in, does; present starts it when a command is
# run. That keeps CHICKEN's garbage collector and scheduler (which expect to
# own the process's stack and signals) out of the editor.
#
#   PRESENT_HAS_CHICKEN   ON when the feature is built
#   PRESENT_CHICKEN_VERSION

option(PRESENT_WITH_CHICKEN "Build the Scheme command palette when CHICKEN is installed" ON)

set(PRESENT_HAS_CHICKEN OFF)

if(NOT PRESENT_WITH_CHICKEN)
    message(STATUS "Scheme command palette disabled (PRESENT_WITH_CHICKEN=OFF)")
    return()
endif()

find_path(CHICKEN_INCLUDE_DIR chicken.h
    PATH_SUFFIXES chicken
    DOC "Directory holding chicken.h (CHICKEN's embedding header)")
find_library(CHICKEN_LIBRARY
    NAMES chicken libchicken
    DOC "CHICKEN's runtime library (libchicken)")

if(NOT CHICKEN_INCLUDE_DIR OR NOT CHICKEN_LIBRARY)
    message(STATUS "CHICKEN Scheme not found: the Scheme command palette is off "
                   "(install CHICKEN to turn it on; scripts/setup_deps.py --list-system-packages names the package)")
    return()
endif()

# The header carries the version the library was built from; report it so a
# mismatch with a different CHICKEN on PATH is visible in the configure log.
file(STRINGS "${CHICKEN_INCLUDE_DIR}/chicken.h" _chicken_major REGEX "^#define C_MAJOR_VERSION")
file(STRINGS "${CHICKEN_INCLUDE_DIR}/chicken.h" _chicken_minor REGEX "^#define C_MINOR_VERSION")
string(REGEX MATCH "[0-9]+" _chicken_major "${_chicken_major}")
string(REGEX MATCH "[0-9]+" _chicken_minor "${_chicken_minor}")
set(PRESENT_CHICKEN_VERSION "${_chicken_major}.${_chicken_minor}")

set(PRESENT_HAS_CHICKEN ON)
message(STATUS "CHICKEN ${PRESENT_CHICKEN_VERSION}: the Scheme command palette is on (${CHICKEN_LIBRARY})")
