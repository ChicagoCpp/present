# present_core: the document model. Depends only on QtCore so it can be unit
# tested headlessly and reused by any front end (Widgets, QML, remote viewer).
qt_add_library(present_core STATIC
    include/present/core/Branding.h
    include/present/core/BulletList.h
    include/present/core/Chapter.h
    include/present/core/CodeLayout.h
    include/present/core/ImageDisplay.h
    include/present/core/WebPage.h
    include/present/core/PdfView.h
    include/present/core/ImpactList.h
    include/present/core/InputRecording.h
    include/present/core/ItemTemplate.h
    include/present/core/LineRange.h
    include/present/core/Markup.h
    include/present/core/PageRect.h
    include/present/core/Preferences.h
    include/present/core/SchemeBridge.h
    include/present/core/SchemeProcess.h
    include/present/core/ScreenCapture.h
    include/present/core/Slide.h
    include/present/core/SourceCode.h
    include/present/core/SpeakerNotes.h
    include/present/core/Steps.h
    include/present/core/SyntaxHighlighter.h
    include/present/core/Transition.h
    include/present/core/Presentation.h
    include/present/core/SlideNavigator.h
    include/present/core/SlideTemplate.h
    include/present/core/SlideTimes.h
    src/BulletList.cpp
    src/Chapter.cpp
    src/CodeLayout.cpp
    src/ImageDisplay.cpp
    src/WebPage.cpp
    src/PdfView.cpp
    src/ImpactList.cpp
    src/InputRecording.cpp
    src/ItemTemplate.cpp
    src/LineRange.cpp
    src/Markup.cpp
    src/Preferences.cpp
    src/Presentation.cpp
    src/SchemeBridge.cpp
    src/SchemeProcess.cpp
    src/ScreenCapture.cpp
    src/SlideNavigator.cpp
    src/SlideTemplate.cpp
    src/SlideTimes.cpp
    src/SourceCode.cpp
    src/SpeakerNotes.cpp
    src/SyntaxHighlighter.cpp
    src/Transition.cpp
)
add_library(present::core ALIAS present_core)

target_include_directories(present_core PUBLIC include)
target_link_libraries(present_core PUBLIC Qt6::Core)
present_enable_warnings(present_core)
