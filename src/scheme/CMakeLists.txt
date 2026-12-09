# The Scheme worker: a small program with CHICKEN built in, started by present
# when the Scheme command palette runs code. It's a program of its own because
# CHICKEN's garbage collector scans the machine stack and its scheduler expects
# to own the process's signals, which an editor full of Qt widgets, threads and
# native dialogs can't safely offer it. See src/scheme/worker.cpp and
# present/core/SchemeProcess.h.
#
# Only built when CHICKEN was found (see cmake/PresentChicken.cmake). It goes
# beside the present executable, so present finds it without being told.

add_executable(present-scheme-worker worker.cpp)
target_include_directories(present-scheme-worker SYSTEM PRIVATE "${CHICKEN_INCLUDE_DIR}")
target_link_libraries(present-scheme-worker PRIVATE "${CHICKEN_LIBRARY}")
target_compile_definitions(present-scheme-worker PRIVATE PRESENT_CHICKEN_VERSION="${PRESENT_CHICKEN_VERSION}")
present_enable_warnings(present-scheme-worker)

if(WIN32)
    # CHICKEN's runtime is a static library there; nothing to copy beside it.
    target_compile_definitions(present-scheme-worker PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
elseif(APPLE)
    # Point the binary at the CHICKEN it was built against, so a Homebrew
    # upgrade moves it along rather than leaving it unloadable.
    get_filename_component(_chicken_libdir "${CHICKEN_LIBRARY}" DIRECTORY)
    set_target_properties(present-scheme-worker PROPERTIES
        INSTALL_RPATH "${_chicken_libdir}"
        BUILD_WITH_INSTALL_RPATH TRUE)
endif()
