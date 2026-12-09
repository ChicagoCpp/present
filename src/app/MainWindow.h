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
	class SoundEffects;
	class VideoPlayer;
	class VirtualCamera;
} // namespace present::media

namespace present::code
{
	class CodeLoader;
	class DownloadCache;
} // namespace present::code

namespace present::app
{
	class InputRecorder;
	class InputReplayer;
	class SlideShowWindow;

	/// The editor: slide list (left), slide canvas (centre), slide properties
	/// (right) and speaker notes (bottom).
	class MainWindow : public QMainWindow
	{
		Q_OBJECT

	public:
		explicit MainWindow(core::Presentation* presentation, QWidget* parent = nullptr);
		~MainWindow() override;

		/// Starts the show and replays the input recording at `path` into it
		/// (Show > Replay Recording, or present --replay <file>); in a window
		/// if `inWindow` (present --replay <file> --window).
		void replayFile(QString const& path, bool inWindow = false);
		/// Show > Start Slide Show in a Window, or present --window.
		void startSlideShowInWindow();

	protected:
		/// Remembers the window's size, place and dock layout for next time.
		void closeEvent(QCloseEvent* event) override;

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
		/// The show window, created the first time it's needed.
		SlideShowWindow* slideShowWindow();
		/// Shows the show window on the projector (a screen other than the editor's).
		void showSlideShow();
		/// Shows the show in an ordinary window, e.g. to share it to a video
		/// meeting from one screen while the editor stays in front.
		void showSlideShowInWindow();
		/// Starts or stops recording input as the show opens and closes.
		void slideShowVisibilityChanged(bool visible);
		void replayRecording();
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
		/// Scheme > Run Scheme Code (Cmd/Ctrl+Shift+P): the Scheme command
		/// palette, which runs code in the built-in CHICKEN (see SchemePalette.h).
		void runSchemeCode();

		core::Presentation* m_presentation;
		core::SlideNavigator* m_navigator;
		remote::RemoteServer* m_remote;
		capture::CaptureManager* m_capture;
		media::VideoPlayer* m_player;
		media::AudioMixer* m_mixer;
		media::VirtualCamera* m_camera;
		code::CodeLoader* m_codeLoader;
		/// Local copies of documents slides show from the web (PDFs), shared by both views.
		code::DownloadCache* m_downloads;
		/// Transitions' sounds, for the editor canvas and the show alike.
		media::SoundEffects* m_sounds;
		SlideShowWindow* m_slideShow = nullptr;
		InputRecorder* m_recorder = nullptr;
		InputReplayer* m_replayer = nullptr;

		QQuickWidget* m_canvas = nullptr;
		QListView* m_slideList = nullptr;
		QLineEdit* m_titleEdit = nullptr;
		QComboBox* m_templateCombo = nullptr;
		/// The slide's entrance transition; the first item follows the template.
		QComboBox* m_transitionCombo = nullptr;
		/// The title of the chapter this slide starts; empty: it continues the
		/// one before (which the placeholder text names).
		QLineEdit* m_chapterEdit = nullptr;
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
		/// Next and previous from the editor, enabled while the show is visible.
		QAction* m_showNext = nullptr;
		QAction* m_showPrevious = nullptr;
		QAction* m_recordInput = nullptr;  ///< checked: record input in every show
		QAction* m_stopReplay = nullptr;
		bool m_syncing = false; ///< true while we push model -> editors, to ignore the echo
	};
} // namespace present::app
