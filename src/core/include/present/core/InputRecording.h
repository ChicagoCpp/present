#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QIODevice>
#include <QPoint>
#include <QPointF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

// Recordings of the presenter's input during a slide show, for replaying it
// later into a running present (rehearsals, demos, reproducing a bug).
//
// The file is JSON Lines (.jsonl): one JSON object per line, written as the
// show goes, so a crash loses at most the last line. The first line is the
// header; every other line is an event, `t` milliseconds after the show began:
//
//   {"format":"present-input","version":1,"slide":0,"step":0,"window":{...},...}
//   {"t":812,"type":"keyPress","key":16777236,"keyName":"Right","mods":0}
//   {"t":2051,"type":"mouseMove","x":0.4812,"y":0.5133,"wx":924,"wy":554,"buttons":0}
//   {"t":2210,"type":"mousePress","x":0.4812,"y":0.5133,...,"button":1,"buttons":1}
//   {"t":813,"type":"navigated","slide":1,"step":0}
//
// Positions are kept two ways: x, y as fractions of the slide page (see
// PageRect.h; outside 0..1 in the letterbox bars), which replay maps onto
// whatever window it plays into, and wx, wy in the recording window's own
// (logical) pixels, for reference. Keys, buttons and modifiers are Qt's
// values (Qt::Key, Qt::MouseButton(s), Qt::KeyboardModifiers).
//
// "navigated" lines record where the show went, as the presenter saw it.
// They are not replayed (the input that caused them is); replay compares
// them with where it ends up.

namespace present::core
{
	/// What a recording knows about the show it came from.
	struct RecordingHeader
	{
		static constexpr int kVersion = 1;

		int version = kVersion;
		QString appVersion;
		QDateTime started;
		QString screenName;
		QSize windowSize; ///< logical pixels
		double devicePixelRatio = 1.0;
		int slideCount = 0;
		/// Where the show was when recording began.
		int slide = 0;
		int step = 0; ///< step index within the slide (SlideNavigator::stepIndex)

		friend bool operator==(RecordingHeader const&, RecordingHeader const&) = default;
	};

	/// One recorded input event, or a navigation or end marker.
	struct InputEvent
	{
		enum class Type
		{
			MousePress,
			MouseRelease,
			MouseDoubleClick, ///< recorded for reference; replay lets Qt make its own from press/release timing
			MouseMove,
			Wheel,
			KeyPress,
			KeyRelease,
			Navigated, ///< the show moved to `slide`, `step`; not replayed
			End,	   ///< the show ended; not replayed
		};

		qint64 timeMs = 0; ///< since recording began
		Type type = Type::MouseMove;

		// Mouse and wheel.
		QPointF pagePosition;	///< fractions of the page
		QPointF windowPosition; ///< logical pixels in the recording window
		int button = 0;			///< Qt::MouseButton that changed
		int buttons = 0;		///< Qt::MouseButtons held after the event
		QPoint angleDelta;		///< wheel, in eighths of a degree
		QPoint pixelDelta;		///< wheel, from touchpads

		// Keys (and modifiers for everything).
		int key = 0; ///< Qt::Key
		QString keyName; ///< for people reading the file, e.g. "Right"; replay ignores it
		QString text;
		bool autoRepeat = false;
		int modifiers = 0; ///< Qt::KeyboardModifiers

		// Navigated.
		int slide = -1;
		int step = -1;

		friend bool operator==(InputEvent const&, InputEvent const&) = default;
	};

	/// "mousePress", "keyRelease", "navigated", ...
	QString inputEventTypeName(InputEvent::Type type);
	std::optional<InputEvent::Type> inputEventType(QStringView name);

	/// One line of the file (with its trailing newline).
	QByteArray toJsonLine(RecordingHeader const& header);
	QByteArray toJsonLine(InputEvent const& event);

	/// A recording read back: the header, the events in time order, and what
	/// couldn't be read (with line numbers); those lines are skipped.
	struct Recording
	{
		RecordingHeader header;
		std::vector<InputEvent> events;
		QStringList problems;
		bool hasHeader = false;
	};
	Recording readRecording(QIODevice& device);

	/// A point in a window showing the slide page letterboxed (as SlideView
	/// does: the largest 16:9 page that fits, centred) as fractions of the
	/// page, and back.
	QPointF toPageFraction(QPointF windowPosition, QSizeF windowSize);
	QPointF fromPageFraction(QPointF pagePosition, QSizeF windowSize);
} // namespace present::core
