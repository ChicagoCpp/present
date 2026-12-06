#pragma once

#include <QMainWindow>
#include <QUrl>

#include <optional>

class QAction;
class QLabel;
class QLineEdit;
class QListView;
class QPlainTextEdit;
class QQuickWidget;

namespace present::core
{
	class Presentation;
	class SlideNavigator;
} // namespace present::core

namespace present::capture
{
	class CaptureManager;
} // namespace present::capture

namespace present::remote
{
	class RemoteServer;
} // namespace present::remote

namespace present::media
{
	class AudioMixer;
	class VideoPlayer;
	class VirtualCamera;
} // namespace present::media

namespace present::app
{
	class SlideShowWindow;

	/// The editor: slide list (left), slide canvas (centre), slide properties
	/// (right) and speaker notes (bottom).
	class MainWindow : public QMainWindow
	{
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
		void toggleVirtualCamera(bool enabled);
		void selectCaptureRegion(QString const& screenName);
		void addVideoFromUrl();
		void addVideoFile();
		void setCurrentVideo(std::optional<QUrl> const& location);

		core::Presentation* m_presentation;
		core::SlideNavigator* m_navigator;
		remote::RemoteServer* m_remote;
		capture::CaptureManager* m_capture;
		media::VideoPlayer* m_player;
		media::AudioMixer* m_mixer;
		media::VirtualCamera* m_camera;
		SlideShowWindow* m_slideShow = nullptr;

		QQuickWidget* m_canvas = nullptr;
		QListView* m_slideList = nullptr;
		QLineEdit* m_titleEdit = nullptr;
		QPlainTextEdit* m_bodyEdit = nullptr;
		QPlainTextEdit* m_notesEdit = nullptr;
		QLabel* m_remoteStatus = nullptr;
		QAction* m_addCapture = nullptr;
		QAction* m_removeCapture = nullptr;
		QAction* m_addVideoUrl = nullptr;
		QAction* m_addVideoFile = nullptr;
		QAction* m_removeVideo = nullptr;
		QAction* m_playVideo = nullptr;
		bool m_syncing = false; ///< true while we push model -> editors, to ignore the echo
	};
} // namespace present::app
