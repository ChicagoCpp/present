# One GoogleTest executable for all unit tests; gtest_discover_tests registers
# each TEST() with CTest individually, so `ctest -R Navigator` etc. work and VS
# Code's Testing panel lists every test.
add_executable(present_tests
    main.cpp
    TestHelpers.h
    code/CodeListingTest.cpp
    code/DownloadCacheTest.cpp
    core/BulletListTest.cpp
    core/ChapterTest.cpp
    core/ImpactListTest.cpp
    core/ImageDisplayTest.cpp
    core/WebPageTest.cpp
    core/PdfViewTest.cpp
    core/InputRecordingTest.cpp
    core/PreferencesTest.cpp
    core/CodeCoreTest.cpp
    core/PageRectTest.cpp
    core/PresentationTest.cpp
    core/ScreenCaptureTest.cpp
    core/SlideNavigatorTest.cpp
    core/SlideTemplateTest.cpp
    core/SlideTimesTest.cpp
    core/SpeakerNotesTest.cpp
    core/SyntaxHighlighterTest.cpp
    core/VideoTest.cpp
    media/AudioDspTest.cpp
    media/VirtualCameraTest.cpp
    remote/SlideStateTest.cpp
    remote/RemoteServerTest.cpp
    vcam/SharedFrameTest.cpp
)
target_include_directories(present_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(present_tests PRIVATE
    present::core
    present::remote
    present::media
    present::code
    present::vcam_protocol
    httplib::httplib     # used as an HTTP client in RemoteServerTest
    Qt6::WebSockets
    GTest::gmock         # GoogleMock matchers; also pulls in GTest::gtest
)
if(WIN32)
    target_compile_definitions(present_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    # Windows has no RPATH: copy the Qt DLLs the tests link against next to the exe.
    add_custom_command(TARGET present_tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:present_tests> $<TARGET_FILE_DIR:present_tests>
        COMMAND_EXPAND_LISTS)
endif()
present_enable_warnings(present_tests)

include(GoogleTest)
# PRE_TEST: discover tests when ctest runs rather than at build time, so a
# missing runtime DLL shows up as a test failure, not a broken build.
# QT_PLUGIN_PATH: lets tests load Qt plugins (e.g. the JPEG writer) from the
# Qt install. Needed on Windows, where Qt's DLLs are copied next to the test
# executable and Qt would otherwise look for plugins there.
gtest_discover_tests(present_tests
    DISCOVERY_MODE PRE_TEST
    PROPERTIES ENVIRONMENT "QT_PLUGIN_PATH=${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}")
