// Custom GoogleTest main: Qt networking (QWebSocket etc.) needs a
// QCoreApplication and its event loop, which gtest_main doesn't provide.
#include <QCoreApplication>

#include <gtest/gtest.h>

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv); // strips --gtest_* flags first
    QCoreApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
