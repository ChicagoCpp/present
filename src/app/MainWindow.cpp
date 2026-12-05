#include "MainWindow.h"

#include "RegionSelector.h"
#include "SlideShowWindow.h"
#include "present/capture/CaptureManager.h"
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"
#include "present/remote/RemoteServer.h"

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QFormLayout>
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
#include <QStatusBar>
#include <QStringList>
#include <QToolBar>

namespace present::app
{
	MainWindow::MainWindow(core::Presentation* presentation, QWidget* parent)
		: QMainWindow(parent)
		, m_presentation(presentation)
		, m_navigator(new core::SlideNavigator(presentation, this))
		, m_remote(new remote::RemoteServer(m_navigator, this))
		, m_capture(new capture::CaptureManager(presentation, m_navigator, this))
	{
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
	}

	MainWindow::~MainWindow()
	{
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
		auto* form = new QWidget;
		auto* layout = new QFormLayout(form);
		layout->addRow(tr("Title"), m_titleEdit);
		layout->addRow(tr("Body"), m_bodyEdit);
		auto* propsDock = new QDockWidget(tr("Slide"), this);
		propsDock->setObjectName(QStringLiteral("slideDock"));
		propsDock->setWidget(form);
		addDockWidget(Qt::RightDockWidgetArea, propsDock);

		// Speaker notes.
		m_notesEdit = new QPlainTextEdit;
		m_notesEdit->setPlaceholderText(tr("Speaker notes (never shown to the audience)"));
		auto* notesDock = new QDockWidget(tr("Speaker Notes"), this);
		notesDock->setObjectName(QStringLiteral("notesDock"));
		notesDock->setWidget(m_notesEdit);
		addDockWidget(Qt::BottomDockWidgetArea, notesDock);

		connect(
			m_titleEdit, &QLineEdit::textEdited, this, &MainWindow::commitEditorsToCurrentSlide);
		connect(
			m_bodyEdit, &QPlainTextEdit::textChanged, this,
			&MainWindow::commitEditorsToCurrentSlide);
		connect(
			m_notesEdit, &QPlainTextEdit::textChanged, this,
			&MainWindow::commitEditorsToCurrentSlide);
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

		QMenu* showMenu = menuBar()->addMenu(tr("S&how"));
		QAction* start =
			showMenu->addAction(tr("&Start Slide Show"), this, &MainWindow::startSlideShow);
		start->setShortcut(QKeySequence(Qt::Key_F5));
		QAction* remote = showMenu->addAction(tr("Start &Remote Viewing"));
		remote->setCheckable(true);
		connect(remote, &QAction::toggled, this, &MainWindow::toggleRemoteViewing);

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
		toolbar->setObjectName(QStringLiteral("mainToolbar"));
		toolbar->addAction(add);
		toolbar->addAction(remove);
		toolbar->addAction(m_addCapture);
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
		bool const enabled = m_navigator->hasCurrent();
		m_titleEdit->setEnabled(enabled);
		m_bodyEdit->setEnabled(enabled);
		m_notesEdit->setEnabled(enabled);
		m_addCapture->setEnabled(enabled && !m_navigator->hasScreenCapture());
		m_removeCapture->setEnabled(m_navigator->hasScreenCapture());

		QModelIndex const index = m_presentation->index(m_navigator->currentIndex());
		if (m_slideList->currentIndex() != index)
		{
			m_slideList->setCurrentIndex(index);
		}
		m_syncing = false;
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
		m_presentation->setSlide(m_navigator->currentIndex(), slide);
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
		if (!m_slideShow)
		{
			m_slideShow = new SlideShowWindow(m_navigator, m_capture);
		}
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
} // namespace present::app
