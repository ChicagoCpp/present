# Source code listings on slides: loads code from text, local files or http(s)
# URLs, highlights it, and lays it out for the QML code view (folded sections,
# highlights that step through the code). Also keeps local copies of documents
# fetched from the web (DownloadCache), for viewers that read only files.
qt_add_library(present_code STATIC
    include/present/code/CodeHtml.h
    include/present/code/CodeListingModel.h
    include/present/code/CodeLoader.h
    include/present/code/DownloadCache.h
    src/CodeHtml.cpp
    src/CodeListingModel.cpp
    src/CodeLoader.cpp
    src/DownloadCache.cpp
)
add_library(present::code ALIAS present_code)

target_include_directories(present_code PUBLIC include)
target_link_libraries(present_code PUBLIC present::core Qt6::Network)
present_enable_warnings(present_code)
