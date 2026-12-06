# Virtual camera: lets meeting apps (Zoom, Meet, Teams) pick present as a
# camera, so a slide's video reaches them at full frame rate.
#
# present_vcam_protocol: the shared-memory contract between the app and the
#   camera (header only, plain C++). Built everywhere so its tests run on every OS.
# present_vcam (Windows): the media source DLL that Windows' Frame Server loads
#   for the camera. It is a COM server; scripts/register_vcam.ps1 installs and
#   registers it (once, as administrator). It must not use Qt.
add_library(present_vcam_protocol INTERFACE
    include/present/vcam/Nv12.h
    include/present/vcam/SharedFrame.h
)
add_library(present::vcam_protocol ALIAS present_vcam_protocol)
target_include_directories(present_vcam_protocol INTERFACE include)

if(WIN32)
    add_library(present_vcam SHARED
        src/Activator.cpp
        src/Activator.h
        src/Common.h
        src/FrameReader.cpp
        src/FrameReader.h
        src/MediaSource.cpp
        src/MediaSource.h
        src/MediaStream.cpp
        src/MediaStream.h
        src/Module.cpp
        src/present_vcam.def
    )
    target_link_libraries(present_vcam PRIVATE
        present::vcam_protocol mfplat mfuuid advapi32 ole32)
    target_compile_definitions(present_vcam PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    # Static C++ runtime: Frame Server loads this DLL from Program Files, where
    # the (debug) runtime DLLs next to present.exe aren't available.
    set_target_properties(present_vcam PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        AUTOMOC OFF)
    present_enable_warnings(present_vcam)
endif()
