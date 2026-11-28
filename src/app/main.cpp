#include "MainWindow.h"

#include "present/core/Presentation.h"

#include <QApplication>

namespace {

void addSampleSlides(present::core::Presentation& deck) {
    deck.appendSlide({.title = QStringLiteral("Welcome to present"),
                      .body = QStringLiteral("A cross-platform slide-show tool built with C++ and Qt."),
                      .notes = QStringLiteral("Introduce yourself. Press F5 to start the show.")});
    deck.appendSlide({.title = QStringLiteral("Widgets + Qt Quick"),
                      .body = QStringLiteral("The editor uses Qt Widgets.\n"
                                             "Slides are rendered with Qt Quick, in the editor "
                                             "and in the full-screen show."),
                      .notes = QStringLiteral("Same SlideView.qml in both places.")});
    deck.appendSlide({.title = QStringLiteral("Follow along on your phone"),
                      .body = QStringLiteral("Show > Start Remote Viewing, then open the URL "
                                             "shown in the status bar."),
                      .notes = QStringLiteral("Phones must be on the same network.")});
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("present"));
    QApplication::setApplicationVersion(QStringLiteral(PRESENT_VERSION));

    present::core::Presentation deck;
    addSampleSlides(deck);

    present::app::MainWindow window(&deck);
    window.resize(1280, 800);
    window.show();
    return QApplication::exec();
}
