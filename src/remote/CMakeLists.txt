# present_remote: lets audience members follow along in their own browser.
#
#   http://<presenter-ip>:<httpPort>/          viewer page (cpp-httplib, own thread)
#   http://<presenter-ip>:<httpPort>/api/state current slide as JSON (polling fallback)
#   http://<presenter-ip>:<httpPort>/api/capture.jpg  still of the slide's live capture
#   ws://<presenter-ip>:<wsPort>               live slide updates (QWebSocketServer)
qt_add_library(present_remote STATIC
    include/present/remote/RemoteServer.h
    include/present/remote/SlideState.h
    include/present/remote/ViewerPage.h
    src/RemoteServer.cpp
    src/SlideState.cpp
    src/ViewerPage.cpp
)
add_library(present::remote ALIAS present_remote)

target_include_directories(present_remote PUBLIC include)
target_link_libraries(present_remote
    PUBLIC present::core Qt6::Gui Qt6::Network Qt6::WebSockets
    PRIVATE httplib::httplib)
if(WIN32)
    target_compile_definitions(present_remote PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
present_enable_warnings(present_remote)
