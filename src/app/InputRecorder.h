#pragma once

#include "present/core/InputRecording.h"
#include "present/core/SlideTimes.h"

#include <QElapsedTimer>
#include <QFile>
#include <QObject>
#include <QPointer>
#include <QString>

class QWindow;

namespace present::core
{
	class SlideNavigator;
} // namespace present::core

namespace present::app
{
	/// Records the presenter's input in the slide show window to a file (see
	/// core/InputRecording.h for the format), from start() to stop().
	///
	/// It watches the whole application (an application event filter) and keeps
	/// what is meant for the show window. Watching the window alone would miss
	/// keys: the show's navigation keys are shortcuts, and a key that triggers
	/// a shortcut never reaches the window as a key press. Before trying
	/// shortcuts, Qt asks the window's focus item whether it wants the key (a
	/// ShortcutOverride event), so key presses are recorded from that, and the
	/// key press that follows when no shortcut takes the key is skipped.
	class InputRecorder : public QObject
	{
		Q_OBJECT

	public:
		explicit InputRecorder(core::SlideNavigator* navigator, QObject* parent = nullptr);
		~InputRecorder() override;

		/// Where recordings go: "recordings" in the app's data folder.
		static QString directory();

		/// Starts a new recording of `window` in directory(). Returns the file's
		/// path, or an empty string (and a warning) if it can't be written.
		QString start(QWindow* window, int slideCount);
		/// Ends the recording (writing an "end" line). Does nothing if not recording.
		void stop();
		bool isRecording() const;
		QString filePath() const;
		/// The slide-times file written beside it (core/SlideTimes.h): when
		/// each slide was first shown, for a video's chapter list.
		QString slideTimesPath() const;
		int eventCount() const;

	protected:
		bool eventFilter(QObject* watched, QEvent* event) override;

	private:
		void write(core::InputEvent event);
		/// A slide-times row, if the current slide is shown for the first time.
		void noteSlideShown();
		bool belongsToWindow(QObject* object) const;

		core::SlideNavigator* m_navigator = nullptr;
		QPointer<QWindow> m_window;
		QFile m_file;
		QFile m_timesFile;
		core::SlideTimes m_slideTimes;
		QElapsedTimer m_clock;
		int m_count = 0;
		// The last key press recorded from a ShortcutOverride, to skip its
		// KeyPress (same key, same timestamp) if the window gets that too.
		bool m_haveOverride = false;
		int m_overrideKey = 0;
		quint64 m_overrideTimestamp = 0;
	};
} // namespace present::app
