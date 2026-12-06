#pragma once

#include "present/core/InputRecording.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

class QWindow;

namespace present::core
{
	class SlideNavigator;
} // namespace present::core

namespace present::app
{
	/// Plays a recording (see core/InputRecording.h) back into the slide show
	/// window: puts the show where the recording began, then injects each
	/// event at its time, as the window system would deliver it, so shortcuts,
	/// clicks, double-clicks and hover all behave as they did live.
	///
	/// Positions are page fractions mapped onto this window, so a recording
	/// made on one screen size plays on another. Keys go to the show window,
	/// which is activated first if needed (shortcuts only work in the active
	/// window). Real input still works during a replay.
	class InputReplayer : public QObject
	{
		Q_OBJECT

	public:
		explicit InputReplayer(core::SlideNavigator* navigator, QObject* parent = nullptr);

		/// Reads a recording. False, with `error` set, if it has no header or
		/// can't be opened; problems with single lines are only reported in
		/// recording().problems.
		bool load(QString const& path, QString* error);
		core::Recording const& recording() const;

		/// Goes to where the recording began and plays once `window` is shown
		/// (at once if it already is), with event times counted from then, as
		/// the recorder counts them. Recording the show should be off meanwhile.
		void play(QWindow* window);
		/// Stops early; finished() still reports.
		void stop();
		bool isActive() const;

	signals:
		void activeChanged(bool active);
		/// A one-line summary: how much was played, and whether the show ended
		/// on the slide and step the recording did.
		void finished(QString const& summary);

	private:
		void begin();
		void dispatchDue();
		void scheduleNext();
		void inject(core::InputEvent const& event);
		void finish(bool stoppedEarly);
		/// Whether any input is still to be played.
		bool hasInputLeft() const;

		core::SlideNavigator* m_navigator = nullptr;
		core::Recording m_recording;
		QString m_path;
		QPointer<QWindow> m_window;
		QElapsedTimer m_clock;
		QTimer m_timer;
		/// Waiting for the show to appear before the clock starts.
		QMetaObject::Connection m_waitForShow;
		size_t m_next = 0;
		int m_injected = 0;
		bool m_active = false;
	};
} // namespace present::app
