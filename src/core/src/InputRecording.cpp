#include "present/core/InputRecording.h"

#include "present/core/PageRect.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace present::core
{
	namespace
	{
		using Type = InputEvent::Type;

		constexpr std::array<std::pair<Type, char16_t const*>, 9> kTypeNames{{
			{Type::MousePress, u"mousePress"},
			{Type::MouseRelease, u"mouseRelease"},
			{Type::MouseDoubleClick, u"mouseDoubleClick"},
			{Type::MouseMove, u"mouseMove"},
			{Type::Wheel, u"wheel"},
			{Type::KeyPress, u"keyPress"},
			{Type::KeyRelease, u"keyRelease"},
			{Type::Navigated, u"navigated"},
			{Type::End, u"end"},
		}};

		QString const kFormat = QStringLiteral("present-input");

		/// Page fractions to 5 places: a 20th of a pixel on a 4K screen.
		double rounded(double value)
		{
			return std::round(value * 100000.0) / 100000.0;
		}

		bool isMouse(Type type)
		{
			return type == Type::MousePress || type == Type::MouseRelease || type == Type::MouseDoubleClick ||
				   type == Type::MouseMove;
		}

		bool isKey(Type type)
		{
			return type == Type::KeyPress || type == Type::KeyRelease;
		}

		QByteArray line(QJsonObject const& object)
		{
			return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
		}

		/// The letterboxed page in a window: its top-left and its scale.
		struct PageInWindow
		{
			QPointF origin;
			double width = 1.0;
			double height = 1.0;
		};

		PageInWindow pageIn(QSizeF windowSize)
		{
			double const w = std::max(1.0, windowSize.width());
			double const h = std::max(1.0, windowSize.height());
			double const width = std::min(w, h * kPageAspectRatio);
			double const height = width / kPageAspectRatio;
			return {.origin = {(w - width) / 2.0, (h - height) / 2.0}, .width = width, .height = height};
		}
	} // namespace

	QString inputEventTypeName(InputEvent::Type type)
	{
		for (auto const& [t, name] : kTypeNames)
		{
			if (t == type)
			{
				return QString::fromUtf16(name);
			}
		}
		return QString();
	}

	std::optional<InputEvent::Type> inputEventType(QStringView name)
	{
		for (auto const& [type, typeName] : kTypeNames)
		{
			if (name == QStringView(typeName))
			{
				return type;
			}
		}
		return std::nullopt;
	}

	QByteArray toJsonLine(RecordingHeader const& header)
	{
		return line({
			{QStringLiteral("format"), kFormat},
			{QStringLiteral("version"), header.version},
			{QStringLiteral("app"), header.appVersion},
			{QStringLiteral("started"), header.started.toString(Qt::ISODateWithMs)},
			{QStringLiteral("screen"), header.screenName},
			{QStringLiteral("window"),
			 QJsonObject{
				 {QStringLiteral("width"), header.windowSize.width()},
				 {QStringLiteral("height"), header.windowSize.height()},
				 {QStringLiteral("devicePixelRatio"), header.devicePixelRatio},
			 }},
			{QStringLiteral("slideCount"), header.slideCount},
			{QStringLiteral("slide"), header.slide},
			{QStringLiteral("step"), header.step},
		});
	}

	QByteArray toJsonLine(InputEvent const& event)
	{
		// Only the fields that mean something for the event's type.
		QJsonObject object{
			{QStringLiteral("t"), event.timeMs},
			{QStringLiteral("type"), inputEventTypeName(event.type)},
		};
		if (isMouse(event.type) || event.type == Type::Wheel)
		{
			object.insert(QStringLiteral("x"), rounded(event.pagePosition.x()));
			object.insert(QStringLiteral("y"), rounded(event.pagePosition.y()));
			object.insert(QStringLiteral("wx"), rounded(event.windowPosition.x()));
			object.insert(QStringLiteral("wy"), rounded(event.windowPosition.y()));
			object.insert(QStringLiteral("buttons"), event.buttons);
		}
		if (isMouse(event.type) && event.type != Type::MouseMove)
		{
			object.insert(QStringLiteral("button"), event.button);
		}
		if (event.type == Type::Wheel)
		{
			object.insert(QStringLiteral("dx"), event.angleDelta.x());
			object.insert(QStringLiteral("dy"), event.angleDelta.y());
			if (!event.pixelDelta.isNull())
			{
				object.insert(QStringLiteral("px"), event.pixelDelta.x());
				object.insert(QStringLiteral("py"), event.pixelDelta.y());
			}
		}
		if (isKey(event.type))
		{
			object.insert(QStringLiteral("key"), event.key);
			if (!event.keyName.isEmpty())
			{
				object.insert(QStringLiteral("keyName"), event.keyName);
			}
			if (!event.text.isEmpty())
			{
				object.insert(QStringLiteral("text"), event.text);
			}
			if (event.autoRepeat)
			{
				object.insert(QStringLiteral("repeat"), true);
			}
		}
		if (isMouse(event.type) || event.type == Type::Wheel || isKey(event.type))
		{
			object.insert(QStringLiteral("mods"), event.modifiers);
		}
		if (event.type == Type::Navigated)
		{
			object.insert(QStringLiteral("slide"), event.slide);
			object.insert(QStringLiteral("step"), event.step);
		}
		return line(object);
	}

	Recording readRecording(QIODevice& device)
	{
		Recording recording;
		int lineNumber = 0;
		while (!device.atEnd())
		{
			QByteArray const text = device.readLine().trimmed();
			++lineNumber;
			if (text.isEmpty())
			{
				continue;
			}
			QJsonParseError error{};
			QJsonObject const o = QJsonDocument::fromJson(text, &error).object();
			if (error.error != QJsonParseError::NoError)
			{
				recording.problems.append(
					QStringLiteral("line %1: %2").arg(lineNumber).arg(error.errorString()));
				continue;
			}

			if (o.contains(QStringLiteral("format")))
			{
				if (o.value(QStringLiteral("format")).toString() != kFormat)
				{
					recording.problems.append(QStringLiteral("line %1: not a present input recording").arg(lineNumber));
					continue;
				}
				RecordingHeader& h = recording.header;
				h.version = o.value(QStringLiteral("version")).toInt();
				if (h.version > RecordingHeader::kVersion)
				{
					recording.problems.append(
						QStringLiteral("line %1: format version %2 is newer than this present reads (%3)")
							.arg(lineNumber)
							.arg(h.version)
							.arg(RecordingHeader::kVersion));
				}
				h.appVersion = o.value(QStringLiteral("app")).toString();
				h.started = QDateTime::fromString(o.value(QStringLiteral("started")).toString(), Qt::ISODateWithMs);
				h.screenName = o.value(QStringLiteral("screen")).toString();
				QJsonObject const window = o.value(QStringLiteral("window")).toObject();
				h.windowSize = {window.value(QStringLiteral("width")).toInt(),
								window.value(QStringLiteral("height")).toInt()};
				h.devicePixelRatio = window.value(QStringLiteral("devicePixelRatio")).toDouble(1.0);
				h.slideCount = o.value(QStringLiteral("slideCount")).toInt();
				h.slide = o.value(QStringLiteral("slide")).toInt();
				h.step = o.value(QStringLiteral("step")).toInt();
				recording.hasHeader = true;
				continue;
			}

			auto const type = inputEventType(o.value(QStringLiteral("type")).toString());
			if (!type)
			{
				recording.problems.append(QStringLiteral("line %1: unknown event type \"%2\"")
											  .arg(lineNumber)
											  .arg(o.value(QStringLiteral("type")).toString()));
				continue;
			}
			InputEvent e;
			e.type = *type;
			e.timeMs = o.value(QStringLiteral("t")).toInteger();
			e.pagePosition = {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()};
			e.windowPosition = {o.value(QStringLiteral("wx")).toDouble(), o.value(QStringLiteral("wy")).toDouble()};
			e.button = o.value(QStringLiteral("button")).toInt();
			e.buttons = o.value(QStringLiteral("buttons")).toInt();
			e.angleDelta = {o.value(QStringLiteral("dx")).toInt(), o.value(QStringLiteral("dy")).toInt()};
			e.pixelDelta = {o.value(QStringLiteral("px")).toInt(), o.value(QStringLiteral("py")).toInt()};
			e.key = o.value(QStringLiteral("key")).toInt();
			e.keyName = o.value(QStringLiteral("keyName")).toString();
			e.text = o.value(QStringLiteral("text")).toString();
			e.autoRepeat = o.value(QStringLiteral("repeat")).toBool();
			e.modifiers = o.value(QStringLiteral("mods")).toInt();
			e.slide = o.value(QStringLiteral("slide")).toInt(-1);
			e.step = o.value(QStringLiteral("step")).toInt(-1);
			recording.events.push_back(e);
		}
		if (!recording.hasHeader)
		{
			recording.problems.prepend(QStringLiteral("no header line: not a present input recording"));
		}
		// Written in order, but a hand-edited file might not be.
		std::stable_sort(recording.events.begin(), recording.events.end(),
						 [](InputEvent const& a, InputEvent const& b) { return a.timeMs < b.timeMs; });
		return recording;
	}

	QPointF toPageFraction(QPointF windowPosition, QSizeF windowSize)
	{
		PageInWindow const page = pageIn(windowSize);
		return {(windowPosition.x() - page.origin.x()) / page.width,
				(windowPosition.y() - page.origin.y()) / page.height};
	}

	QPointF fromPageFraction(QPointF pagePosition, QSizeF windowSize)
	{
		PageInWindow const page = pageIn(windowSize);
		return {page.origin.x() + pagePosition.x() * page.width, page.origin.y() + pagePosition.y() * page.height};
	}
} // namespace present::core
