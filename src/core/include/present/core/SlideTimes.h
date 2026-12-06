#pragma once

#include <QSet>
#include <QString>

#include <optional>

// When each slide was first shown during a slide show, as CSV: the times to
// list as chapters under a video of the talk (YouTube reads "0:00 Intro"
// lines in a description). InputRecorder writes one file per show, beside
// its input recording, with the same name ending "-slides.csv":
//
//   time,title
//   0:00,Presenter's Present
//   0:42,Slideshows Suck
//   3:05,"Live capture, video and more"
//
// Times count from the show starting (as input recordings do), so a video
// whose recording began earlier needs that offset added. A slide gets a row
// only the first time it's shown: going back over it adds nothing.

namespace present::core
{
	/// A time as YouTube writes chapter times: "0:00", "4:07", "1:02:03".
	/// Rounded down to the second, so it never points past the slide's start.
	QString youTubeTimestamp(qint64 ms);

	/// One CSV field: as it is, or in double quotes (with quotes doubled) if
	/// it has a comma, a quote or a line break (RFC 4180).
	QString csvField(QString const& text);

	/// The rows of one show's slide-times file.
	class SlideTimes
	{
	public:
		/// The first line: "time,title\n".
		static QString header();

		/// The row for slide `index` reached at `ms`, if it hasn't been shown
		/// before in this show. An empty title is written "Slide <n>".
		std::optional<QString> firstVisit(int index, qint64 ms, QString const& title);

	private:
		QSet<int> m_shown;
	};
} // namespace present::core
