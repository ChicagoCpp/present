#pragma once

#include <QMainWindow>
#include <QUrl>

#include <optional>

class QAction;
class QComboBox;
class QDockWidget;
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

namespace present::code
{
	class CodeLoader;
} // namespace present::code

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
		/// Refills the template picker from the deck's templates.
		void refreshTemplateList();
		/// Marks the current step's part of the speaker notes (see
		/// core/SpeakerNotes.h), scrolls it into view if scroll (on navigation,
		/// not while typing), and shows the slide and step in the title.
		void followNotesToStep(bool scroll);
		void addSlide();
		void deleteSlide();
		void startSlideShow();
		void toggleRemoteViewing(bool enabled);
		void toggleVirtualCamera(bool enabled);
		void selectCaptureRegion(QString const& screenName);
		void addVideoFromUrl();
		void addVideoFile();
		void setCurrentVideo(std::optional<QUrl> const& location);
		void addCodeFile();
		void addCodeFromUrl();
		void addCode(QUrl const& location);
		void removeCode();

		core::Presentation* m_presentation;
		core::SlideNavigator* m_navigator;
		remote::RemoteServer* m_remote;
		capture::CaptureManager* m_capture;
		media::VideoPlayer* m_player;
		media::AudioMixer* m_mixer;
		media::VirtualCamera* m_camera;
		code::CodeLoader* m_codeLoader;
		SlideShowWindow* m_slideShow = nullptr;

		QQuickWidget* m_canvas = nullptr;
		QListView* m_slideList = nullptr;
		QLineEdit* m_titleEdit = nullptr;
		QComboBox* m_templateCombo = nullptr;
		QPlainTextEdit* m_bodyEdit = nullptr;
		QPlainTextEdit* m_notesEdit = nullptr;
		QDockWidget* m_notesDock = nullptr;
		QLabel* m_remoteStatus = nullptr;
		QAction* m_addCapture = nullptr;
		QAction* m_removeCapture = nullptr;
		QAction* m_addVideoUrl = nullptr;
		QAction* m_addVideoFile = nullptr;
		QAction* m_removeVideo = nullptr;
		QAction* m_playVideo = nullptr;
		QAction* m_addCodeFile = nullptr;
		QAction* m_addCodeUrl = nullptr;
		QAction* m_removeCode = nullptr;
		QAction* m_endSlideShow = nullptr; ///< enabled while the show is visible
		bool m_syncing = false; ///< true while we push model -> editors, to ignore the echo
	};
} // namespace present::app
