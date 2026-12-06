# Video playback and audio mixing: plays a slide's video, and mixes its sound
# with the microphone into an output device (the input of a virtual mic).
qt_add_library(present_media STATIC
    include/present/media/AudioDsp.h
    include/present/media/AudioMixer.h
    include/present/media/VideoPlayer.h
    src/AudioDsp.cpp
    src/AudioMixer.cpp
    src/VideoPlayer.cpp
)
add_library(present::media ALIAS present_media)

target_include_directories(present_media PUBLIC include)
target_link_libraries(present_media PUBLIC present::core Qt6::Multimedia)
present_enable_warnings(present_media)
