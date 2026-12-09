# The `present` application: Qt Widgets for the editor chrome, Qt Quick for
# rendering slides. SlideView.qml is the single slide renderer, used both by
# the editor canvas (QQuickWidget) and the full-screen show (QQuickView), so
# what you edit is exactly what the audience sees.
qt_add_executable(present
    main.cpp
    MainWindow.h
    MainWindow.cpp
    SlideShowWindow.h
    SlideShowWindow.cpp
    RegionSelector.h
    RegionSelector.cpp
    AudioMixerPanel.h
    AudioMixerPanel.cpp
    InputRecorder.h
    InputRecorder.cpp
    InputReplayer.h
    InputReplayer.cpp
    MarkupHelper.h
    SchemePalette.h
    SchemePalette.cpp
)

set_source_files_properties(qml/CodeStyle.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set(_present_qml_files
    qml/SlideView.qml
    qml/SlideShow.qml
    qml/LiveCapture.qml
    qml/VideoClip.qml
    qml/CodeView.qml
    qml/CodeStyle.qml
    qml/SlideText.qml
    qml/Decoration.qml
    qml/TextBackdrop.qml
    qml/BulletListView.qml
    qml/ImpactListView.qml
    qml/ImageDisplayView.qml
    qml/ChapterIndexView.qml
    qml/ItemCard.qml
    qml/WebPageView.qml
    qml/PdfPageView.qml
)
# The browser itself (it imports QtWebEngine) only when Qt has WebEngine;
# WebPageView loads it by name, and shows a placeholder without it.
if(PRESENT_HAS_WEBENGINE)
    list(APPEND _present_qml_files qml/WebSurface.qml)
endif()
# Likewise the PDF renderer (it imports QtQuick.Pdf), loaded by PdfPageView.
if(PRESENT_HAS_PDF)
    list(APPEND _present_qml_files qml/PdfSurface.qml)
endif()
qt_add_qml_module(present
    URI Present.Ui
    VERSION 1.0
    QML_FILES ${_present_qml_files}
)

target_link_libraries(present PRIVATE
    present::core
    present::remote
    present::capture
    present::media
    present::code
    Qt6::Widgets
    Qt6::Quick
    Qt6::QuickWidgets
)
target_compile_definitions(present PRIVATE
    PRESENT_VERSION="${PROJECT_VERSION}"
    # Demo media and code for the built-in deck (main.cpp), found in the source tree.
    PRESENT_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
    PRESENT_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
if(PRESENT_HAS_WEBENGINE)
    target_link_libraries(present PRIVATE Qt6::WebEngineQuick)
    target_compile_definitions(present PRIVATE PRESENT_HAS_WEBENGINE=1)
else()
    target_compile_definitions(present PRIVATE PRESENT_HAS_WEBENGINE=0)
endif()
if(PRESENT_HAS_PDF)
    target_link_libraries(present PRIVATE Qt6::PdfQuick)
    target_compile_definitions(present PRIVATE PRESENT_HAS_PDF=1)
else()
    target_compile_definitions(present PRIVATE PRESENT_HAS_PDF=0)
endif()
# Options > Run Scheme Code, when CHICKEN was found (cmake/PresentChicken.cmake):
# the worker must be built with the app that starts it.
if(PRESENT_HAS_CHICKEN)
    target_compile_definitions(present PRIVATE PRESENT_HAS_CHICKEN=1)
    add_dependencies(present present-scheme-worker)
else()
    target_compile_definitions(present PRIVATE PRESENT_HAS_CHICKEN=0)
endif()
if(TARGET present_vcam)
    # Build the camera DLL with the app; scripts/register_vcam.ps1 installs it.
    add_dependencies(present present_vcam)
endif()
present_enable_warnings(present)

set_target_properties(present PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_GUI_IDENTIFIER org.chicagocpp.present
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

# Windows has no RPATH: the Qt DLLs, plugins and QML modules must sit next to
# the .exe. windeployqt copies them so F5 in VS Code just works.
if(WIN32 AND PRESENT_DEPLOY_QT_ON_BUILD)
    if(TARGET Qt6::windeployqt)
        set(_windeployqt "$<TARGET_FILE:Qt6::windeployqt>")
    else()
        find_program(_windeployqt windeployqt HINTS "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}" REQUIRED)
    endif()
    add_custom_command(TARGET present POST_BUILD
        COMMAND "${_windeployqt}" --no-translations --no-compiler-runtime --verbose 0
                --qmldir "${CMAKE_CURRENT_SOURCE_DIR}/qml" "$<TARGET_FILE:present>"
        COMMENT "windeployqt: copying Qt runtime next to present.exe"
        VERBATIM)
endif()
