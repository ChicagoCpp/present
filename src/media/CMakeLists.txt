# Video playback, audio mixing and the virtual camera: plays a slide's video,
# mixes its sound with the microphone into an output device (the input of a
# virtual mic), and shows its picture on a virtual camera.
qt_add_library(present_media STATIC
    include/present/media/AudioDsp.h
    include/present/media/AudioMixer.h
    include/present/media/SoundEffects.h
    include/present/media/VideoPlayer.h
    include/present/media/VirtualCamera.h
    src/AudioDsp.cpp
    src/AudioMixer.cpp
    src/SoundEffects.cpp
    src/VideoPlayer.cpp
    src/VirtualCamera.cpp
    src/VirtualCameraBackend.h
)
if(WIN32)
    target_sources(present_media PRIVATE src/VirtualCameraWindows.cpp)
    target_link_libraries(present_media PRIVATE mfplat advapi32)
else()
    target_sources(present_media PRIVATE src/VirtualCameraNone.cpp)
endif()
add_library(present::media ALIAS present_media)

target_include_directories(present_media PUBLIC include)
target_link_libraries(present_media
    PUBLIC present::core Qt6::Multimedia
    PRIVATE present::vcam_protocol)
present_enable_warnings(present_media)
