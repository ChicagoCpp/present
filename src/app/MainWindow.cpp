#include "MainWindow.h"

#include "AudioMixerPanel.h"
#include "InputRecorder.h"
#include "InputReplayer.h"
#include "RegionSelector.h"
#include "SchemePalette.h"
#include "SlideShowWindow.h"
#include "present/capture/CaptureManager.h"
#include "present/code/CodeLoader.h"
#include "present/code/DownloadCache.h"
#include "present/core/Preferences.h"
#include "present/core/SchemeBridge.h"
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"
#include "present/core/SpeakerNotes.h"
#include "present/media/AudioMixer.h"
#include "present/media/SoundEffects.h"
#include "present/media/VideoPlayer.h"
#include "present/media/VirtualCamera.h"
#include "present/remote/RemoteServer.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QInputDialog>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QQmlError>
#include <QQuickItem>
#include <QQuickWidget>
#include <QScreen>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStringList>
#include <QTextBlock>
#include <QToolBar>

namespace present::app
{
	MainWindow::MainWindow(core::Presentation* presentation, QWidget* parent)
		: QMainWindow(parent)
		, m_presentation(presentation)
		, m_navigator(new core::SlideNavigator(presentation, this))
		, m_remote(new remote::RemoteServer(m_navigator, this))
		, m_capture(new capture::CaptureManager(presentation, m_navigator, this))
		, m_player(new media::VideoPlayer(m_navigator, this))
		, m_mixer(new media::AudioMixer(this))
		, m_camera(new media::VirtualCamera(this))
		, m_codeLoader(new code::CodeLoader(this))
		, m_downloads(new code::DownloadCache(
			  QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/downloads"), this))
		, m_sounds(new media::SoundEffects(this))
		, m_recorder(new InputRecorder(m_navigator, this))
		, m_replayer(new InputReplayer(m_navigator, this))
	{
		// The video's sound also goes into the microphone mix, and its picture
		// to the virtual camera.
		connect(m_player, &media::VideoPlayer::audioBuffer, m_mixer, &media::AudioMixer::addMediaAudio);
		connect(m_player, &media::VideoPlayer::videoFrame, m_camera, &media::VirtualCamera::showFrame);
		// Sound effects (a transition's sound) go into the mix too.
		m_sounds->addMixer(m_mixer);
		connect(
			m_camera, &media::VirtualCamera::error, this,
			[this](QString const& message)
			{ QMessageBox::warning(this, tr("Virtual Camera"), message); });
		setWindowTitle(QStringLiteral("present"));
		createCanvas();
		createDocks();
		createActions();

		m_remoteStatus = new QLabel(this);
		statusBar()->addPermanentWidget(m_remoteStatus);

		connect(
			m_navigator, &core::SlideNavigator::currentChanged, this,
			&MainWindow::syncEditorsFromCurrentSlide);
		// Remote viewers get capture stills (on slide load, then 1/second).
		connect(m_capture, &capture::CaptureManager::snapshot, m_remote, &remote::RemoteServer::setCaptureImage);
		connect(
			m_capture, &capture::CaptureManager::regionSelectionRequested, this,
			&MainWindow::selectCaptureRegion);
		syncEditorsFromCurrentSlide();

		// Where the window was, and how its docks were arranged, last time.
		// restoreGeometry() keeps the window on a screen that still exists.
		core::Preferences const preferences;
		if (!restoreGeometry(preferences.mainWindowGeometry()))
		{
			resize(1280, 800); // first run
		}
		restoreState(preferences.mainWindowState());
	}

	void MainWindow::closeEvent(QCloseEvent* event)
	{
		core::Preferences preferences;
		preferences.setMainWindowGeometry(saveGeometry());
		preferences.setMainWindowState(saveState());
		QMainWindow::closeEvent(event);
		if (!event->isAccepted())
		{
			return;
		}
		// The editor is the app: closing it ends everything. The show is a
		// window of its own (no parent), and Qt quits only when the last
		// window closes, so a show left up would keep present running with
		// no editor. End it the usual way (which finishes its recording), then
		// quit; the destructor deletes it.
		if (m_slideShow)
		{
			m_slideShow->close();
		}
		QCoreApplication::quit();
	}

	MainWindow::~MainWindow()
	{
		m_recorder->stop(); // finish the file while the show still exists
		delete m_slideShow; // a top-level QWindow, not owned by the widget tree
	}

	void MainWindow::createCanvas()
	{
		m_canvas = new QQuickWidget(this);
		m_canvas->setResizeMode(QQuickWidget::SizeRootObjectToView);
		// Load by QML module URI + type name (see qt_add_qml_module in CMakeLists.txt).
		m_canvas->loadFromModule("Present.Ui", "SlideView");
		if (m_canvas->status() == QQuickWidget::Error)
		{
			QStringList errors;
			for (QQmlError const& e : m_canvas->errors())
			{
				errors << e.toString();
			}
			qFatal("Failed to load SlideView.qml:\n%s", qPrintable(errors.join('\n')));
		}
		m_canvas->rootObject()->setProperty(
			"navigator", QVariant::fromValue<QObject*>(m_navigator));
		m_canvas->rootObject()->setProperty("capture", QVariant::fromValue<QObject*>(m_capture));
		m_canvas->rootObject()->setProperty("player", QVariant::fromValue<QObject*>(m_player));
		m_canvas->rootObject()->setProperty("codeLoader", QVariant::fromValue<QObject*>(m_codeLoader));
		m_canvas->rootObject()->setProperty("sounds", QVariant::fromValue<QObject*>(m_sounds));
		m_canvas->rootObject()->setProperty(
			"monospaceFamily", QFontDatabase::systemFont(QFontDatabase::FixedFont).family());
		m_canvas->rootObject()->setProperty("webEngineAvailable", bool(PRESENT_HAS_WEBENGINE));
		m_canvas->rootObject()->setProperty("pdfAvailable", bool(PRESENT_HAS_PDF));
		m_canvas->rootObject()->setProperty("downloads", QVariant::fromValue<QObject*>(m_downloads));
		setCentralWidget(m_canvas);
	}

	void MainWindow::createDocks()
	{
		// Slide list: a plain Widgets view over the same model QML observes.
		m_slideList = new QListView;
		m_slideList->setModel(m_presentation);
		m_slideList->setSelectionMode(QAbstractItemView::SingleSelection);
		connect(
			m_slideList->selectionModel(), &QItemSelectionModel::currentChanged, this,
			[this](QModelIndex const& current)
			{
				if (current.isValid())
				{
					m_navigator->setCurrentIndex(current.row());
				}
			});
		auto* listDock = new QDockWidget(tr("Slides"), this);
		listDock->setObjectName(QStringLiteral("slidesDock"));
		listDock->setWidget(m_slideList);
		addDockWidget(Qt::LeftDockWidgetArea, listDock);

		// Slide properties.
		m_titleEdit = new QLineEdit;
		m_bodyEdit = new QPlainTextEdit;
		m_templateCombo = new QComboBox;
		m_templateCombo->setToolTip(tr("The look of this slide: one of the deck's templates"));
		m_transitionCombo = new QComboBox;
		m_transitionCombo->setToolTip(tr("How this slide comes on when you move forward to it"));
		// Data: a transition kind's name (core::transitionKindName); empty
		// follows the template, and that item's text is set in syncEditors.
		m_transitionCombo->addItem(QString(), QString());
		m_transitionCombo->addItem(tr("None"), QStringLiteral("none"));
		m_transitionCombo->addItem(tr("Fade in"), QStringLiteral("fade"));
		m_transitionCombo->addItem(tr("Slide in from left"), QStringLiteral("left"));
		m_transitionCombo->addItem(tr("Slide in from right"), QStringLiteral("right"));
		m_transitionCombo->addItem(tr("Slide in from top"), QStringLiteral("top"));
		m_transitionCombo->addItem(tr("Slide in from bottom"), QStringLiteral("bottom"));
		m_transitionCombo->addItem(tr("Slam in"), QStringLiteral("slam"));
		m_transitionCombo->addItem(tr("Pop in"), QStringLiteral("pop"));
		m_transitionCombo->addItem(tr("Split open"), QStringLiteral("split"));
		m_chapterEdit = new QLineEdit;
		m_chapterEdit->setToolTip(
			tr("Type a title to start a chapter at this slide; it runs until the next slide that starts one. "
			   "The footer's bar shows how far through its chapter the show is, in the chapter's colour."));
		auto* form = new QWidget;
		auto* layout = new QFormLayout(form);
		layout->addRow(tr("Template"), m_templateCombo);
		layout->addRow(tr("Transition"), m_transitionCombo);
		layout->addRow(tr("Chapter"), m_chapterEdit);
		layout->addRow(tr("Title"), m_titleEdit);
		layout->addRow(tr("Body"), m_bodyEdit);
		auto* propsDock = new QDockWidget(tr("Slide"), this);
		propsDock->setObjectName(QStringLiteral("slideDock"));
		propsDock->setWidget(form);
		addDockWidget(Qt::RightDockWidgetArea, propsDock);

		// Speaker notes.
		m_notesEdit = new QPlainTextEdit;
		m_notesEdit->setPlaceholderText(tr("Speaker notes (never shown to the audience)"));
		m_notesEdit->setToolTip(
			tr("Start a line with a step number in brackets, e.g. \"[2]\", to have that step's "
			   "notes marked and scrolled into view as you step through the slide."));
		m_notesDock = new QDockWidget(tr("Speaker Notes"), this);
		m_notesDock->setObjectName(QStringLiteral("notesDock"));
		m_notesDock->setWidget(m_notesEdit);
		addDockWidget(Qt::BottomDockWidgetArea, m_notesDock);

		// Microphone + video audio mix, for a virtual microphone.
		auto* mixerDock = new QDockWidget(tr("Audio Mixer"), this);
		mixerDock->setObjectName(QStringLiteral("mixerDock"));
		mixerDock->setWidget(new AudioMixerPanel(m_mixer));
		addDockWidget(Qt::RightDockWidgetArea, mixerDock);

		connect(
			m_titleEdit, &QLineEdit::textEdited, this, &MainWindow::commitEditorsToCurrentSlide);
		connect(
			m_templateCombo, &QComboBox::activated, this, &MainWindow::commitEditorsToCurrentSlide);
		connect(m_chapterEdit, &QLineEdit::textEdited, this, &MainWindow::commitEditorsToCurrentSlide);
		connect(
			m_transitionCombo, &QComboBox::activated, this, &MainWindow::commitEditorsToCurrentSlide);
		connect(m_presentation, &core::Presentation::templatesChanged, this, &MainWindow::refreshTemplateList);
		refreshTemplateList();
		connect(
			m_bodyEdit, &QPlainTextEdit::textChanged, this,
			&MainWindow::commitEditorsToCurrentSlide);
		connect(
			m_notesEdit, &QPlainTextEdit::textChanged, this,
			&MainWindow::commitEditorsToCurrentSlide);
		connect(m_navigator, &core::SlideNavigator::stepChanged, this, [this] { followNotesToStep(false); });
		connect(m_navigator, &core::SlideNavigator::navigated, this, [this] { followNotesToStep(true); });
	}

	void MainWindow::createActions()
	{
		QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
		QAction* quit = fileMenu->addAction(tr("&Quit"), qApp, &QApplication::quit);
		quit->setShortcut(QKeySequence::Quit);

		QMenu* slideMenu = menuBar()->addMenu(tr("&Slide"));
		QAction* add = slideMenu->addAction(tr("&New Slide"), this, &MainWindow::addSlide);
		add->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_M));
		QAction* remove = slideMenu->addAction(tr("&Delete Slide"), this, &MainWindow::deleteSlide);
		slideMenu->addSeparator();
		m_addCapture = slideMenu->addAction(
			tr("Add &Live Capture"), m_capture, &capture::CaptureManager::addToCurrentSlide);
		m_removeCapture = slideMenu->addAction(
			tr("Remove Li&ve Capture"), m_capture,
			&capture::CaptureManager::removeFromCurrentSlide);
		slideMenu->addSeparator();
		m_addVideoUrl =
			slideMenu->addAction(tr("Add &Video from URL…"), this, &MainWindow::addVideoFromUrl);
		m_addVideoFile =
			slideMenu->addAction(tr("Add Video &File…"), this, &MainWindow::addVideoFile);
		m_removeVideo = slideMenu->addAction(
			tr("Remo&ve Video"), this, [this] { setCurrentVideo(std::nullopt); });
		m_playVideo = slideMenu->addAction(
			tr("&Play/Pause Video"), m_player, &media::VideoPlayer::togglePlayback);
		m_playVideo->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Space));
		slideMenu->addSeparator();
		m_addCodeFile = slideMenu->addAction(tr("Add &Code File…"), this, &MainWindow::addCodeFile);
		m_addCodeUrl =
			slideMenu->addAction(tr("Add Code from U&RL…"), this, &MainWindow::addCodeFromUrl);
		m_removeCode = slideMenu->addAction(tr("Remove All C&ode"), this, &MainWindow::removeCode);
		slideMenu->addSeparator();
		// Steps (e.g. a code highlight moving through the code); see core/Steps.h.
		QAction* nextStep = slideMenu->addAction(
			tr("Ne&xt Step"), m_navigator, &core::SlideNavigator::next);
		nextStep->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right));
		QAction* previousStep = slideMenu->addAction(
			tr("Previous S&tep"), m_navigator, &core::SlideNavigator::previous);
		previousStep->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left));

		QMenu* showMenu = menuBar()->addMenu(tr("S&how"));
		QAction* start =
			showMenu->addAction(tr("&Start Slide Show"), this, &MainWindow::startSlideShow);
		start->setShortcut(QKeySequence(Qt::Key_F5));
		QAction* startInWindow = showMenu->addAction(
			tr("Start Slide Show in a &Window"), this, &MainWindow::startSlideShowInWindow);
		startInWindow->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F5));
		startInWindow->setToolTip(
			tr("For sharing the show to a video meeting from one screen: share the "
			   "\"present: slide show\" window and keep the editor in front"));
		// Next and previous from the editor during a show, for when it's behind
		// the editor (in a window) or on another screen. Page Down/Up are what
		// presentation clickers send. Off when there's no show, so the arrows
		// keep their usual jobs; a text box being typed in keeps them anyway.
		m_showNext = showMenu->addAction(tr("&Next"), m_navigator, &core::SlideNavigator::next);
		m_showNext->setShortcuts({QKeySequence(Qt::Key_PageDown), QKeySequence(Qt::Key_Right)});
		m_showNext->setEnabled(false);
		m_showPrevious =
			showMenu->addAction(tr("&Previous"), m_navigator, &core::SlideNavigator::previous);
		m_showPrevious->setShortcuts({QKeySequence(Qt::Key_PageUp), QKeySequence(Qt::Key_Left)});
		m_showPrevious->setEnabled(false);
		// Esc here too: with the show on another screen, a click on the editor
		// takes the keyboard from the show.
		m_endSlideShow = showMenu->addAction(
			tr("&End Slide Show"), this,
			[this]
			{
				if (m_slideShow)
				{
					m_slideShow->close();
				}
			});
		m_endSlideShow->setShortcut(QKeySequence(Qt::Key_Escape));
		m_endSlideShow->setEnabled(false);
		showMenu->addSeparator();
		// Input recording: on by default, remembered between runs.
		m_recordInput = showMenu->addAction(tr("Record &Input During Shows"));
		m_recordInput->setCheckable(true);
		m_recordInput->setToolTip(
			tr("Saves the show's mouse and keyboard input to a file that can be replayed"));
		m_recordInput->setChecked(core::Preferences().recordShowInput());
		connect(
			m_recordInput, &QAction::toggled, this,
			[](bool on) { core::Preferences().setRecordShowInput(on); });
		showMenu->addAction(tr("Re&play Recording…"), this, &MainWindow::replayRecording);
		m_stopReplay = showMenu->addAction(tr("Stop Rep&lay"), m_replayer, &InputReplayer::stop);
		m_stopReplay->setEnabled(false);
		connect(m_replayer, &InputReplayer::activeChanged, m_stopReplay, &QAction::setEnabled);
		connect(
			m_replayer, &InputReplayer::finished, this,
			[this](QString const& summary) { statusBar()->showMessage(summary, 15000); });
		showMenu->addAction(
			tr("Open Recordings &Folder"), this,
			[]
			{
				QDir().mkpath(InputRecorder::directory());
				QDesktopServices::openUrl(QUrl::fromLocalFile(InputRecorder::directory()));
			});
		showMenu->addSeparator();
		QAction* remote = showMenu->addAction(tr("Start &Remote Viewing"));
		remote->setCheckable(true);
		connect(remote, &QAction::toggled, this, &MainWindow::toggleRemoteViewing);
		if (media::VirtualCamera::isAvailable())
		{
			QAction* camera = showMenu->addAction(tr("Send Video to Virtual &Camera"));
			camera->setCheckable(true);
			camera->setToolTip(tr("Adds a camera named \"present\" that meeting apps can choose; "
								  "it shows the current slide's video"));
			connect(camera, &QAction::toggled, this, &MainWindow::toggleVirtualCamera);
			connect(
				m_camera, &media::VirtualCamera::runningChanged, camera,
				[this, camera]
				{
					QSignalBlocker const block(camera);
					camera->setChecked(m_camera->isRunning());
				});
		}

		QMenu* schemeMenu = menuBar()->addMenu(tr("S&cheme"));
		// The command palette: type Scheme, press Return, read the result. Only
		// when CHICKEN was found while configuring (cmake/PresentChicken.cmake),
		// because there's no worker to run it in otherwise.
		QAction* scheme = schemeMenu->addAction(tr("&Run Scheme Code…"), this, &MainWindow::runSchemeCode);
		scheme->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P));
		scheme->setToolTip(tr("Evaluate Scheme in the built-in CHICKEN (Ctrl/Cmd+Shift+P)"));
		if (!PRESENT_HAS_CHICKEN)
		{
			scheme->setEnabled(false);
			scheme->setToolTip(tr("This build has no Scheme: CHICKEN wasn't found when configuring"));
		}

		QMenu* helpMenu = menuBar()->addMenu(tr("&Help"));
		helpMenu->addAction(
			tr("&About"), this,
			[this]
			{
				QMessageBox::about(
					this, tr("About present"),
					tr("<b>present</b> %1<br>Cross-platform slide shows with Qt.<br>"
					   "MIT licensed.")
						.arg(QApplication::applicationVersion()));
			});

		QToolBar* toolbar = addToolBar(tr("Main"));
		toolbar->setObjectName(QStringLiteral("mainToolBar")); // for saveState()/restoreState()
		toolbar->setObjectName(QStringLiteral("mainToolbar"));
		toolbar->addAction(add);
		toolbar->addAction(remove);
		toolbar->addAction(m_addCapture);
		toolbar->addAction(m_addVideoUrl);
		toolbar->addSeparator();
		toolbar->addAction(start);
		toolbar->addAction(remote);
	}

	void MainWindow::syncEditorsFromCurrentSlide()
	{
		m_syncing = true;
		core::Slide const slide = m_navigator->currentSlide();
		// Only touch editors whose text differs, so the cursor doesn't jump while typing.
		if (m_titleEdit->text() != slide.title)
		{
			m_titleEdit->setText(slide.title);
		}
		if (m_bodyEdit->toPlainText() != slide.body)
		{
			m_bodyEdit->setPlainText(slide.body);
		}
		if (m_notesEdit->toPlainText() != slide.notes)
		{
			m_notesEdit->setPlainText(slide.notes);
		}
		// A key the deck doesn't have shows as the default, which is what's drawn.
		int const templateRow = m_templateCombo->findData(slide.templateKey);
		m_templateCombo->setCurrentIndex(templateRow >= 0 ? templateRow : 0);
		// The first item says what following the template gives.
		QString const templateKind =
			core::transitionKindName(m_presentation->templateFor(slide).transition.kind);
		int const templateKindRow = std::max(1, m_transitionCombo->findData(templateKind));
		m_transitionCombo->setItemText(
			0, tr("Template's (%1)").arg(m_transitionCombo->itemText(templateKindRow).toLower()));
		int const transitionRow =
			slide.entranceTransition
				? m_transitionCombo->findData(core::transitionKindName(slide.entranceTransition->kind))
				: 0;
		// A kind the list doesn't offer (typing) shows as the template's.
		m_transitionCombo->setCurrentIndex(std::max(0, transitionRow));
		QString const chapterTitle = slide.chapter ? slide.chapter->title : QString();
		if (m_chapterEdit->text() != chapterTitle)
		{
			m_chapterEdit->setText(chapterTitle);
		}
		// On a slide that continues a chapter, say which.
		auto const chapter = m_presentation->chapterAt(m_navigator->currentIndex());
		m_chapterEdit->setPlaceholderText(
			slide.chapter ? tr("(untitled chapter)")
			: chapter	  ? tr("Continues \"%1\"; type to start a new chapter").arg(chapter->title)
						  : tr("None; type to start a chapter here"));
		bool const enabled = m_navigator->hasCurrent();
		m_chapterEdit->setEnabled(enabled);
		m_templateCombo->setEnabled(enabled);
		m_transitionCombo->setEnabled(enabled);
		m_titleEdit->setEnabled(enabled);
		m_bodyEdit->setEnabled(enabled);
		m_notesEdit->setEnabled(enabled);
		m_addCapture->setEnabled(enabled && !m_navigator->hasScreenCapture());
		m_removeCapture->setEnabled(m_navigator->hasScreenCapture());
		// "Add" on a slide that already has a video replaces it.
		m_addVideoUrl->setEnabled(enabled);
		m_addVideoFile->setEnabled(enabled);
		m_removeVideo->setEnabled(m_navigator->hasVideo());
		m_playVideo->setEnabled(m_navigator->hasVideo());
		m_addCodeFile->setEnabled(enabled);
		m_addCodeUrl->setEnabled(enabled);
		m_removeCode->setEnabled(m_navigator->codeCount() > 0);
		followNotesToStep(false);

		QModelIndex const index = m_presentation->index(m_navigator->currentIndex());
		if (m_slideList->currentIndex() != index)
		{
			m_slideList->setCurrentIndex(index);
		}
		m_syncing = false;
	}

	void MainWindow::followNotesToStep(bool scroll)
	{
		if (!m_navigator->hasCurrent())
		{
			m_notesDock->setWindowTitle(tr("Speaker Notes"));
			m_notesEdit->setExtraSelections({});
			return;
		}
		QString title = tr("Speaker Notes — Slide %1 / %2")
							.arg(m_navigator->currentIndex() + 1)
							.arg(m_navigator->count());
		if (m_navigator->stepCount() > 0)
		{
			title += tr(" · Step %1 / %2").arg(m_navigator->stepIndex()).arg(m_navigator->stepCount());
		}
		m_notesDock->setWindowTitle(title);

		// Mark the step's part of the notes, and scroll it to the top. Only
		// when the notes use anchors: plain notes stay as they are.
		QString const notes = m_notesEdit->toPlainText();
		bool hasAnchors = false;
		for (QStringView line : QStringView(notes).split(u'\n'))
		{
			hasAnchors = hasAnchors || core::notesAnchor(line) >= 0;
		}
		core::NotesSection const section =
			hasAnchors ? core::notesForStep(notes, m_navigator->step()) : core::NotesSection{};
		QList<QTextEdit::ExtraSelection> selections;
		QTextDocument* document = m_notesEdit->document();
		for (int line = section.firstLine; !section.isEmpty() && line <= section.lastLine; ++line)
		{
			QTextEdit::ExtraSelection selection;
			selection.cursor = QTextCursor(document->findBlockByNumber(line));
			selection.format.setBackground(QColor(0xff, 0xf1, 0xb8)); // as CodeStyle.highlight
			selection.format.setProperty(QTextFormat::FullWidthSelection, true);
			selections.append(selection);
		}
		m_notesEdit->setExtraSelections(selections);
		if (scroll && hasAnchors)
		{
			QTextBlock const block = document->findBlockByNumber(std::max(section.firstLine, 0));
			// A plain text edit scrolls by (wrapped) lines.
			m_notesEdit->verticalScrollBar()->setValue(section.isEmpty() ? 0 : block.firstLineNumber());
		}
	}

	void MainWindow::commitEditorsToCurrentSlide()
	{
		if (m_syncing || !m_navigator->hasCurrent())
		{
			return;
		}
		// Update only the fields these editors own; keep the rest of the slide
		// (subtitle, live capture, ...) as it is.
		core::Slide slide = m_navigator->currentSlide();
		slide.title = m_titleEdit->text();
		slide.body = m_bodyEdit->toPlainText();
		slide.notes = m_notesEdit->toPlainText();
		// Only when the box was changed, so editing other fields keeps a
		// chapter started in code without a title.
		QString const chapterTitle = m_chapterEdit->text();
		if (chapterTitle != (slide.chapter ? slide.chapter->title : QString()))
		{
			if (chapterTitle.isEmpty())
			{
				slide.chapter.reset();
			}
			else
			{
				// Keep its own colour, if it has one.
				core::Chapter chapter = slide.chapter.value_or(core::Chapter{});
				chapter.title = chapterTitle;
				slide.chapter = chapter;
			}
		}
		QString const pickedTemplate = m_templateCombo->currentData().toString();
		// Leave a key the deck doesn't have (shown as the default) alone unless changed.
		if (!(pickedTemplate.isEmpty() && m_templateCombo->findData(slide.templateKey) < 0))
		{
			slide.templateKey = pickedTemplate;
		}
		QString const pickedTransition = m_transitionCombo->currentData().toString();
		if (pickedTransition.isEmpty())
		{
			// As with templates: a kind the list doesn't offer shows as the
			// template's; leave it alone unless the presenter picks another.
			bool const offered = !slide.entranceTransition ||
								 m_transitionCombo->findData(
									 core::transitionKindName(slide.entranceTransition->kind)) >= 0;
			if (offered)
			{
				slide.entranceTransition.reset();
			}
		}
		else if (auto const kind = core::transitionKind(pickedTransition);
				 kind && (!slide.entranceTransition || slide.entranceTransition->kind != *kind))
		{
			// Keep the slide's own timing; otherwise start from the template's.
			core::Transition transition =
				slide.entranceTransition.value_or(m_presentation->templateFor(slide).transition);
			transition.kind = *kind;
			slide.entranceTransition = transition;
		}
		m_presentation->setSlide(m_navigator->currentIndex(), slide);
	}

	void MainWindow::refreshTemplateList()
	{
		m_syncing = true;
		m_templateCombo->clear();
		// Empty data: the slide follows the deck's default template.
		m_templateCombo->addItem(
			tr("Deck default (%1)").arg(m_presentation->defaultTemplateKey()), QString());
		for (auto const& [key, slideTemplate] : m_presentation->templates())
		{
			m_templateCombo->addItem(
				slideTemplate.displayName.isEmpty() ? key : slideTemplate.displayName, key);
		}
		int const row = m_templateCombo->findData(m_navigator->currentSlide().templateKey);
		m_templateCombo->setCurrentIndex(row >= 0 ? row : 0);
		m_syncing = false;
	}

	void MainWindow::addSlide()
	{
		int const at =
			m_navigator->hasCurrent() ? m_navigator->currentIndex() + 1 : m_presentation->count();
		core::Slide slide;
		slide.title = tr("New slide");
		m_presentation->insertSlide(at, slide);
		m_navigator->setCurrentIndex(at);
		m_titleEdit->setFocus();
		m_titleEdit->selectAll();
	}

	void MainWindow::deleteSlide()
	{
		if (m_navigator->hasCurrent())
		{
			m_presentation->removeSlide(m_navigator->currentIndex());
		}
	}

	void MainWindow::startSlideShow()
	{
		if (m_presentation->count() == 0)
		{
			return;
		}
		showSlideShow();
	}

	void MainWindow::startSlideShowInWindow()
	{
		if (m_presentation->count() == 0)
		{
			return;
		}
		showSlideShowInWindow();
	}

	void MainWindow::showSlideShowInWindow()
	{
		slideShowWindow()->showInWindow(
			SlideShowWindow::windowedGeometry(core::Preferences().showWindowGeometry(), screen()));
		statusBar()->showMessage(
			tr("Share the \"present: slide show\" window in the meeting, then bring the editor to the "
			   "front: Page Down/Up or the arrows step the show from here. Don't minimise the show."),
			20000);
	}

	SlideShowWindow* MainWindow::slideShowWindow()
	{
		if (!m_slideShow)
		{
			m_slideShow = new SlideShowWindow(m_navigator, m_capture, m_player, m_codeLoader, m_downloads);
			m_slideShow->rootObject()->setProperty("sounds", QVariant::fromValue<QObject*>(m_sounds));
			connect(m_slideShow, &QWindow::visibleChanged, m_endSlideShow, &QAction::setEnabled);
			connect(m_slideShow, &QWindow::visibleChanged, m_showNext, &QAction::setEnabled);
			connect(m_slideShow, &QWindow::visibleChanged, m_showPrevious, &QAction::setEnabled);
			// A minimised window isn't drawn, so a meeting sharing it would see
			// a frozen slide.
			connect(
				m_slideShow, &QWindow::windowStateChanged, this,
				[this](Qt::WindowState state)
				{
					if (m_slideShow->isWindowed() && state == Qt::WindowMinimized)
					{
						statusBar()->showMessage(
							tr("The show is minimised, so it isn't drawn: a meeting sharing it sees a "
							   "frozen slide. Restore it and leave it behind the editor instead."),
							15000);
					}
				});
			connect(m_slideShow, &QWindow::visibleChanged, this, &MainWindow::slideShowVisibilityChanged);
		}
		return m_slideShow;
	}

	void MainWindow::slideShowVisibilityChanged(bool visible)
	{
		// Both views play the same transitions: while the show is up, only it
		// plays their sounds, so each is heard once.
		m_canvas->rootObject()->setProperty("soundsEnabled", !visible);
		if (!visible)
		{
			if (m_slideShow->isWindowed())
			{
				core::Preferences().setShowWindowGeometry(m_slideShow->geometry());
			}
			if (m_recorder->isRecording())
			{
				int const events = m_recorder->eventCount();
				QString const path = m_recorder->filePath();
				QString const times = QFileInfo(m_recorder->slideTimesPath()).fileName();
				m_recorder->stop();
				statusBar()->showMessage(tr("Show input saved: %1 (%2 events); slide times in %3")
											 .arg(QDir::toNativeSeparators(path))
											 .arg(events)
											 .arg(times),
										 15000);
			}
			m_replayer->stop();
			return;
		}
		// Not while replaying: that would record the replay.
		if (m_recordInput->isChecked() && !m_replayer->isActive() && !m_recorder->isRecording())
		{
			QString const path = m_recorder->start(m_slideShow, m_presentation->count());
			if (!path.isEmpty())
			{
				statusBar()->showMessage(tr("Recording show input to %1").arg(QDir::toNativeSeparators(path)));
			}
		}
	}

	void MainWindow::replayRecording()
	{
		QString const path = QFileDialog::getOpenFileName(
			this, tr("Replay Recording"), InputRecorder::directory(), tr("Input recordings (*.jsonl);;All files (*)"));
		if (!path.isEmpty())
		{
			replayFile(path);
		}
	}

	void MainWindow::replayFile(QString const& path, bool inWindow)
	{
		QString error;
		if (!m_replayer->load(path, &error))
		{
			QMessageBox::warning(this, tr("Replay Recording"), error);
			return;
		}
		core::Recording const& recording = m_replayer->recording();
		if (!recording.problems.isEmpty())
		{
			qWarning().noquote() << "present: replaying" << path << "with problems:\n "
								 << recording.problems.join(QStringLiteral("\n  "));
		}
		if (recording.header.slideCount != m_presentation->count())
		{
			statusBar()->showMessage(tr("This recording was made with %1 slides; the deck has %2. Replaying anyway.")
										 .arg(recording.header.slideCount)
										 .arg(m_presentation->count()),
									 15000);
		}
		if (m_presentation->count() == 0)
		{
			return;
		}
		// Active before the show appears, so it isn't recorded.
		m_replayer->play(slideShowWindow());
		if (inWindow)
		{
			showSlideShowInWindow();
		}
		else
		{
			showSlideShow();
		}
	}

	void MainWindow::showSlideShow()
	{
		slideShowWindow();
		// Prefer a screen other than the one the editor is on (i.e. the projector).
		QScreen* target = screen();
		for (QScreen* s : QGuiApplication::screens())
		{
			if (s != screen())
			{
				target = s;
				break;
			}
		}
		m_slideShow->showOn(target);
	}

	void MainWindow::toggleRemoteViewing(bool enabled)
	{
		if (!enabled)
		{
			m_remote->stop();
			m_remoteStatus->clear();
			return;
		}
		if (!m_remote->start())
		{
			m_remoteStatus->setText(tr("Remote viewing failed to start"));
			return;
		}
		QStringList urls;
		for (QUrl const& url : m_remote->viewerUrls())
		{
			urls << url.toString();
		}
		m_remoteStatus->setText(tr("Audience URL: %1").arg(urls.join(QStringLiteral("  |  "))));
	}

	void MainWindow::toggleVirtualCamera(bool enabled)
	{
		if (!enabled)
		{
			m_camera->stop();
			statusBar()->showMessage(tr("Virtual camera off"), 5000);
			return;
		}
		if (m_camera->start())
		{
			statusBar()->showMessage(
				tr("Virtual camera on: choose \"present\" as the camera in your meeting app"),
				10000);
		}
	}

	void MainWindow::selectCaptureRegion(QString const& screenName)
	{
		QScreen* target = nullptr;
		for (QScreen* s : QGuiApplication::screens())
		{
			if (s->name() == screenName)
			{
				target = s;
			}
		}
		if (!target)
		{
			return;
		}
		auto* selector = new RegionSelector(target);
		connect(
			selector, &RegionSelector::selected, m_capture,
			[this, screenName](QRect const& region) { m_capture->useRegion(screenName, region); });
		selector->showFullScreen();
		selector->activateWindow();
	}

	void MainWindow::addVideoFromUrl()
	{
		bool ok = false;
		QString const text = QInputDialog::getText(
			this, tr("Add Video"),
			tr("Direct link to a video file or stream (.mp4, .webm, .m3u8, …).\n"
			   "Web pages such as a YouTube watch link won't play."),
			QLineEdit::Normal, QString(), &ok);
		QUrl const url = QUrl::fromUserInput(text.trimmed());
		if (ok && url.isValid() && !url.isEmpty())
		{
			setCurrentVideo(url);
		}
	}

	void MainWindow::addVideoFile()
	{
		QString const path = QFileDialog::getOpenFileName(
			this, tr("Add Video File"), QString(),
			tr("Videos (*.mp4 *.m4v *.mov *.webm *.mkv *.avi);;All files (*)"));
		if (!path.isEmpty())
		{
			setCurrentVideo(QUrl::fromLocalFile(path));
		}
	}

	void MainWindow::addCodeFile()
	{
		QString const path = QFileDialog::getOpenFileName(this, tr("Add Code File"));
		if (!path.isEmpty())
		{
			addCode(QUrl::fromLocalFile(path));
		}
	}

	void MainWindow::addCodeFromUrl()
	{
		bool ok = false;
		QString const text = QInputDialog::getText(
			this, tr("Add Code"),
			tr("Link to the raw source file (e.g. a \"raw\" link on GitHub), or a local path."),
			QLineEdit::Normal, QString(), &ok);
		QUrl const url = QUrl::fromUserInput(text.trimmed());
		if (ok && url.isValid() && !url.isEmpty())
		{
			addCode(url);
		}
	}

	void MainWindow::addCode(QUrl const& location)
	{
		if (!m_navigator->hasCurrent())
		{
			return;
		}
		core::Slide slide = m_navigator->currentSlide();
		slide.code.push_back(core::SourceCode{.location = location});
		m_presentation->setSlide(m_navigator->currentIndex(), slide);
	}

	void MainWindow::removeCode()
	{
		if (!m_navigator->hasCurrent())
		{
			return;
		}
		core::Slide slide = m_navigator->currentSlide();
		slide.code.clear();
		m_presentation->setSlide(m_navigator->currentIndex(), slide);
	}

	void MainWindow::runSchemeCode()
	{
		SchemePalette palette(this);
		// A bridge per palette: it acts on the open deck, so `present-...`
		// procedures reach the slide the presenter is looking at.
		core::SchemeBridge bridge(m_navigator, m_presentation);
		palette.setBridge(&bridge);
		palette.exec();
	}

	void MainWindow::setCurrentVideo(std::optional<QUrl> const& location)
	{
		if (!m_navigator->hasCurrent())
		{
			return;
		}
		core::Slide slide = m_navigator->currentSlide();
		if (!location)
		{
			slide.video.reset();
		}
		else
		{
			// Replacing a slide's video keeps its placement and options.
			core::Video video = slide.video.value_or(core::Video{});
			video.location = *location;
			slide.video = video;
		}
		m_presentation->setSlide(m_navigator->currentIndex(), slide);
	}
} // namespace present::app
