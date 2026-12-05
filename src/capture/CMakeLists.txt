# present_capture: live mirroring of screens, windows and screen regions onto
# slides, using Qt Multimedia's QScreenCapture / QWindowCapture.
qt_add_library(present_capture STATIC
    include/present/capture/CaptureManager.h
    src/CaptureManager.cpp
)
add_library(present::capture ALIAS present_capture)

target_include_directories(present_capture PUBLIC include)
target_link_libraries(present_capture PUBLIC present::core Qt6::Gui Qt6::Multimedia)
present_enable_warnings(present_capture)
