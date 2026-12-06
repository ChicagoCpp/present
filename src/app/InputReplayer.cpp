#include "InputReplayer.h"

#include "present/core/SlideNavigator.h"

#include <QFile>
#include <QFileInfo>
#include <QWindow>

#include <algorithm>

// QtGui's entry points for simulated input: what QtTest's mouse, key and wheel
// functions call. They deliver an event as if it came from the window system
// (through shortcuts, double-click detection, hover), which sending a
// QKeyEvent to the window would not. Declared here so the app needn't link
// QtTest; they are exported by QtGui, but internal, so check them when moving
// to a new Qt version (QtTest/qtestmouse.h, qtestkeyboard.h, qtestwheel.h).
Q_GUI_EXPORT void qt_handleMouseEvent(QWindow* window, QPointF const& local, QPointF const& global,
									  Qt::MouseButtons state, Qt::MouseButton button, QEvent::Type type,
									  Qt::KeyboardModifiers mods, int timestamp);
Q_GUI_EXPORT void qt_handleKeyEvent(QWindow* window, QEvent::Type type, int key, Qt::KeyboardModifiers mods,
									QString const& text, bool autorep, ushort count);
Q_GUI_EXPORT void qt_handleWheelEvent(QWindow* window, QPointF const& local, QPointF const& global,
									  QPoint pixelDelta, QPoint angleDelta, Qt::KeyboardModifiers mods,
									  Qt::ScrollPhase phase);

namespace present::app
{
	namespace
	{
		using Type = core::InputEvent::Type;

		bool isReplayed(Type type)
		{
			// Qt makes double-clicks itself from the presses' timing; navigation
			// and end lines are records, not input.
			return type != Type::MouseDoubleClick && type != Type::Navigated && type != Type::End;
		}
	} // namespace

	InputReplayer::InputReplayer(core::SlideNavigator* navigator, QObject* parent)
		: QObject(parent)
		, m_navigator(navigator)
	{
		m_timer.setSingleShot(true);
		m_timer.setTimerType(Qt::PreciseTimer);
		connect(&m_timer, &QTimer::timeout, this, &InputReplayer::dispatchDue);
	}

	bool InputReplayer::load(QString const& path, QString* error)
	{
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
		{
			*error = tr("Can't open %1: %2").arg(path, file.errorString());
			return false;
		}
		m_recording = core::readRecording(file);
		m_path = path;
		if (!m_recording.hasHeader)
		{
			*error = tr("%1 isn't a present input recording.").arg(path);
			return false;
		}
		return true;
	}

	core::Recording const& InputReplayer::recording() const
	{
		return m_recording;
	}

	void InputReplayer::play(QWindow* window)
	{
		stop();
		m_window = window;
		m_next = 0;
		m_injected = 0;
		m_active = true;
		emit activeChanged(true);
		m_navigator->goTo(m_recording.header.slide, m_recording.header.step);

		// The recorder's clock starts when the show appears, so replay's does
		// too: then time 0 is the same moment in both, and a video that
		// autoplays on the first slide runs as long before each event as it
		// did live. A fixed wait instead would give it that much extra time.
		if (window && window->isVisible())
		{
			begin();
		}
		else if (window)
		{
			m_waitForShow = connect(window, &QWindow::visibleChanged, this, [this](bool visible) {
				if (visible)
				{
					begin();
				}
			});
		}
		else
		{
			finish(false);
		}
	}

	void InputReplayer::begin()
	{
		disconnect(m_waitForShow);
		if (!m_active)
		{
			return;
		}
		if (m_window)
		{
			m_window->requestActivate();
		}
		m_clock.start();
		scheduleNext();
	}

	void InputReplayer::stop()
	{
		if (m_active)
		{
			// Stopped with nothing left to play (e.g. the recording's last key
			// ended the show) is finishing, not stopping early.
			finish(hasInputLeft());
		}
	}

	bool InputReplayer::hasInputLeft() const
	{
		return std::any_of(m_recording.events.begin() + qsizetype(std::min(m_next, m_recording.events.size())),
						   m_recording.events.end(), [](core::InputEvent const& e) { return isReplayed(e.type); });
	}

	bool InputReplayer::isActive() const
	{
		return m_active;
	}

	void InputReplayer::scheduleNext()
	{
		while (m_next < m_recording.events.size() && !isReplayed(m_recording.events[m_next].type))
		{
			++m_next;
		}
		if (m_next >= m_recording.events.size())
		{
			finish(false);
			return;
		}
		qint64 const due = m_recording.events[m_next].timeMs - m_clock.elapsed();
		m_timer.start(int(std::max<qint64>(0, due)));
	}

	void InputReplayer::dispatchDue()
	{
		// Everything due by now, in order (a busy event loop can fall behind).
		while (m_active && m_next < m_recording.events.size() &&
			   m_recording.events[m_next].timeMs <= m_clock.elapsed())
		{
			if (!m_window || !m_window->isVisible())
			{
				finish(hasInputLeft()); // the show was closed
				return;
			}
			core::InputEvent const& event = m_recording.events[m_next++];
			if (isReplayed(event.type))
			{
				inject(event);
			}
		}
		if (m_active)
		{
			scheduleNext();
		}
	}

	void InputReplayer::inject(core::InputEvent const& event)
	{
		QWindow* window = m_window;
		// Clamped into the window: a point recorded on its very edge can land a
		// hair outside after rounding, and Qt wouldn't deliver it.
		QPointF local = core::fromPageFraction(event.pagePosition, window->size());
		local.setX(std::clamp(local.x(), 0.0, std::max(0.0, window->width() - 1.0)));
		local.setY(std::clamp(local.y(), 0.0, std::max(0.0, window->height() - 1.0)));
		QPointF const global = window->mapToGlobal(local);
		auto const mods = Qt::KeyboardModifiers::fromInt(event.modifiers);
		auto const buttons = Qt::MouseButtons::fromInt(event.buttons);
		int const timestamp = int(m_clock.elapsed());
		// Counted first: the last key may end the show, which reports at once.
		++m_injected;
		switch (event.type)
		{
		case Type::MousePress:
			qt_handleMouseEvent(window, local, global, buttons, Qt::MouseButton(event.button),
								QEvent::MouseButtonPress, mods, timestamp);
			break;
		case Type::MouseRelease:
			qt_handleMouseEvent(window, local, global, buttons, Qt::MouseButton(event.button),
								QEvent::MouseButtonRelease, mods, timestamp);
			break;
		case Type::MouseMove:
			qt_handleMouseEvent(window, local, global, buttons, Qt::NoButton, QEvent::MouseMove, mods, timestamp);
			break;
		case Type::Wheel:
			qt_handleWheelEvent(window, local, global, event.pixelDelta, event.angleDelta, mods, Qt::NoScrollPhase);
			break;
		case Type::KeyPress:
		case Type::KeyRelease:
			// Shortcuts only fire in the active window.
			if (!window->isActive())
			{
				window->requestActivate();
			}
			qt_handleKeyEvent(window, event.type == Type::KeyPress ? QEvent::KeyPress : QEvent::KeyRelease,
							  event.key, mods, event.text, event.autoRepeat, 1);
			break;
		case Type::MouseDoubleClick:
		case Type::Navigated:
		case Type::End:
			--m_injected; // not replayed (never passed here)
			return;
		}
	}

	void InputReplayer::finish(bool stoppedEarly)
	{
		disconnect(m_waitForShow);
		m_timer.stop();
		m_active = false;

		// Where the recording says the show ended, against where it did now.
		int recordedSlide = m_recording.header.slide;
		int recordedStep = m_recording.header.step;
		for (core::InputEvent const& event : m_recording.events)
		{
			if (event.type == Type::Navigated)
			{
				recordedSlide = event.slide;
				recordedStep = event.step;
			}
		}
		QString summary = tr("Replayed %1 events from %2").arg(m_injected).arg(QFileInfo(m_path).fileName());
		if (stoppedEarly)
		{
			summary += tr(" (stopped early)");
		}
		else if (m_navigator->currentIndex() == recordedSlide && m_navigator->stepIndex() == recordedStep)
		{
			summary += tr(": ended on slide %1, step %2, as recorded").arg(recordedSlide + 1).arg(recordedStep);
		}
		else
		{
			summary += tr(": ended on slide %1, step %2, but the recording ended on slide %3, step %4")
						   .arg(m_navigator->currentIndex() + 1)
						   .arg(m_navigator->stepIndex())
						   .arg(recordedSlide + 1)
						   .arg(recordedStep);
		}
		emit activeChanged(false);
		emit finished(summary);
	}
} // namespace present::app
