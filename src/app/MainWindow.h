#pragma once

#include <QMainWindow>

class QLabel;
class QLineEdit;
class QListView;
class QPlainTextEdit;
class QQuickWidget;

namespace present::core {
class Presentation;
class SlideNavigator;
} // namespace present::core

namespace present::remote {
class RemoteServer;
}

namespace present::app {

class SlideShowWindow;

/// The editor: slide list (left), slide canvas (centre), slide properties
/// (right) and speaker notes (bottom).
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(core::Presentation* presentation, QWidget* parent = nullptr);
    ~MainWindow() override;

private:
    void createCanvas();
    void createDocks();
    void createActions();

    void syncEditorsFromCurrentSlide();
    void commitEditorsToCurrentSlide();
    void addSlide();
    void deleteSlide();
    void startSlideShow();
    void toggleRemoteViewing(bool enabled);

    core::Presentation* m_presentation;
    core::SlideNavigator* m_navigator;
    remote::RemoteServer* m_remote;
    SlideShowWindow* m_slideShow = nullptr;

    QQuickWidget* m_canvas = nullptr;
    QListView* m_slideList = nullptr;
    QLineEdit* m_titleEdit = nullptr;
    QPlainTextEdit* m_bodyEdit = nullptr;
    QPlainTextEdit* m_notesEdit = nullptr;
    QLabel* m_remoteStatus = nullptr;
    bool m_syncing = false; ///< true while we push model -> editors, to ignore the echo
};

} // namespace present::app
