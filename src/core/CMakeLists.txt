# present_core: the document model. Depends only on QtCore so it can be unit
# tested headlessly and reused by any front end (Widgets, QML, remote viewer).
qt_add_library(present_core STATIC
    include/present/core/PageRect.h
    include/present/core/ScreenCapture.h
    include/present/core/Slide.h
    include/present/core/Presentation.h
    include/present/core/SlideNavigator.h
    src/Presentation.cpp
    src/ScreenCapture.cpp
    src/SlideNavigator.cpp
)
add_library(present::core ALIAS present_core)

target_include_directories(present_core PUBLIC include)
target_link_libraries(present_core PUBLIC Qt6::Core)
present_enable_warnings(present_core)
