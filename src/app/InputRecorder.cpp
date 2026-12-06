#include "InputRecorder.h"

#include "present/core/SlideNavigator.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QWheelEvent>
#include <QWindow>

namespace present::app
{
	namespace
	{
		using Type = core::InputEvent::Type;

		/// "Right", "Shift", "A"; empty for keys with no name.
		QString keyName(int key)
		{
			return QKeySequence(key).toString(QKeySequence::PortableText);
		}
	} // namespace

	InputRecorder::InputRecorder(core::SlideNavigator* navigator, QObject* parent)
		: QObject(parent)
		, m_navigator(navigator)
	{
		// Where the show went, as the presenter saw it: for reading the file,
		// and for replay to check it ends up in the same place.
		connect(
			m_navigator, &core::SlideNavigator::navigated, this,
			[this]
			{
				if (isRecording())
				{
					write({.type = Type::Navigated,
						   .slide = m_navigator->currentIndex(),
						   .step = m_navigator->stepIndex()});
					noteSlideShown();
				}
			});
	}

	InputRecorder::~InputRecorder()
	{
		stop();
	}

	QString InputRecorder::directory()
	{
		return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
			   QStringLiteral("/recordings");
	}

	QString InputRecorder::start(QWindow* window, int slideCount)
	{
		stop();
		QDir().mkpath(directory());
		QString const name =
			QStringLiteral("show-%1.jsonl").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
		m_file.setFileName(directory() + u'/' + name);
		if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
		{
			qWarning() << "present: can't record show input to" << m_file.fileName() << m_file.errorString();
			return QString();
		}
		m_window = window;
		m_count = 0;
		m_haveOverride = false;
		m_file.write(core::toJsonLine(core::RecordingHeader{
			.appVersion = QCoreApplication::applicationVersion(),
			.started = QDateTime::currentDateTime(),
			.screenName = window->screen() ? window->screen()->name() : QString(),
			.windowSize = window->size(),
			.devicePixelRatio = window->devicePixelRatio(),
			.slideCount = slideCount,
			.slide = m_navigator->currentIndex(),
			.step = m_navigator->stepIndex(),
		}));
		m_file.flush();

		// Beside it, when each slide was first shown (see core/SlideTimes.h).
		// Not having it doesn't stop the input recording.
		QString timesPath = m_file.fileName();
		timesPath.replace(timesPath.size() - 6, 6, QStringLiteral("-slides.csv")); // was ".jsonl"
		m_slideTimes = core::SlideTimes();
		m_timesFile.setFileName(timesPath);
		if (m_timesFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
		{
			m_timesFile.write(core::SlideTimes::header().toUtf8());
		}
		else
		{
			qWarning() << "present: can't write slide times to" << timesPath << m_timesFile.errorString();
		}

		m_clock.start();
		noteSlideShown(); // the slide the show opens on, at 0:00
		QCoreApplication::instance()->installEventFilter(this);
		return m_file.fileName();
	}

	void InputRecorder::noteSlideShown()
	{
		if (!m_timesFile.isOpen())
		{
			return;
		}
		if (auto const row = m_slideTimes.firstVisit(m_navigator->currentIndex(), m_clock.elapsed(), m_navigator->title()))
		{
			m_timesFile.write(row->toUtf8());
			m_timesFile.flush(); // as the input: a crash keeps what's written
		}
	}

	void InputRecorder::stop()
	{
		if (!isRecording())
		{
			return;
		}
		QCoreApplication::instance()->removeEventFilter(this);
		write({.type = Type::End});
		m_file.close();
		m_timesFile.close();
		m_window = nullptr;
	}

	bool InputRecorder::isRecording() const
	{
		return m_file.isOpen();
	}

	QString InputRecorder::filePath() const
	{
		return m_file.fileName();
	}

	QString InputRecorder::slideTimesPath() const
	{
		return m_timesFile.fileName();
	}

	int InputRecorder::eventCount() const
	{
		return m_count;
	}

	void InputRecorder::write(core::InputEvent event)
	{
		event.timeMs = m_clock.elapsed();
		m_file.write(core::toJsonLine(event));
		// A line at a time, so a crash keeps everything before it.
		m_file.flush();
		++m_count;
	}

	bool InputRecorder::belongsToWindow(QObject* object) const
	{
		if (!m_window)
		{
			return false;
		}
		if (object == m_window.data())
		{
			return true;
		}
		auto* item = qobject_cast<QQuickItem*>(object);
		return item && item->window() == m_window.data();
	}

	bool InputRecorder::eventFilter(QObject* watched, QEvent* event)
	{
		// Spontaneous: from the window system, not Qt Quick passing an event on
		// to an item (which would record it twice).
		if (!event->spontaneous() || !belongsToWindow(watched))
		{
			return false;
		}
		switch (event->type())
		{
		case QEvent::ShortcutOverride:
		case QEvent::KeyPress:
		case QEvent::KeyRelease:
		{
			auto* key = static_cast<QKeyEvent*>(event);
			bool const press = event->type() != QEvent::KeyRelease;
			if (event->type() == QEvent::KeyPress && m_haveOverride && key->key() == m_overrideKey &&
				key->timestamp() == m_overrideTimestamp)
			{
				m_haveOverride = false; // recorded already, from its ShortcutOverride
				break;
			}
			if (event->type() == QEvent::ShortcutOverride)
			{
				m_haveOverride = true;
				m_overrideKey = key->key();
				m_overrideTimestamp = key->timestamp();
			}
			write({.type = press ? Type::KeyPress : Type::KeyRelease,
				   .key = key->key(),
				   .keyName = keyName(key->key()),
				   .text = key->text(),
				   .autoRepeat = key->isAutoRepeat(),
				   .modifiers = int(key->modifiers().toInt())});
			break;
		}
		case QEvent::MouseButtonPress:
		case QEvent::MouseButtonRelease:
		case QEvent::MouseButtonDblClick:
		case QEvent::MouseMove:
		{
			if (watched != m_window.data())
			{
				break;
			}
			auto* mouse = static_cast<QMouseEvent*>(event);
			Type const type = event->type() == QEvent::MouseButtonPress	   ? Type::MousePress
							  : event->type() == QEvent::MouseButtonRelease ? Type::MouseRelease
							  : event->type() == QEvent::MouseButtonDblClick ? Type::MouseDoubleClick
																			 : Type::MouseMove;
			write({.type = type,
				   .pagePosition = core::toPageFraction(mouse->position(), m_window->size()),
				   .windowPosition = mouse->position(),
				   .button = int(mouse->button()),
				   .buttons = int(mouse->buttons().toInt()),
				   .modifiers = int(mouse->modifiers().toInt())});
			break;
		}
		case QEvent::Wheel:
		{
			if (watched != m_window.data())
			{
				break;
			}
			auto* wheel = static_cast<QWheelEvent*>(event);
			write({.type = Type::Wheel,
				   .pagePosition = core::toPageFraction(wheel->position(), m_window->size()),
				   .windowPosition = wheel->position(),
				   .buttons = int(wheel->buttons().toInt()),
				   .angleDelta = wheel->angleDelta(),
				   .pixelDelta = wheel->pixelDelta(),
				   .modifiers = int(wheel->modifiers().toInt())});
			break;
		}
		default:
			break;
		}
		return false; // only watching
	}
} // namespace present::app
