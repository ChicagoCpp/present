#include "present/core/Transition.h"

#include <array>
#include <utility>

namespace present::core
{
	namespace
	{
		constexpr std::array<std::pair<Transition::Kind, char16_t const*>, 10> kNames{{
			{Transition::Kind::None, u"none"},
			{Transition::Kind::Fade, u"fade"},
			{Transition::Kind::SlideFromLeft, u"left"},
			{Transition::Kind::SlideFromRight, u"right"},
			{Transition::Kind::SlideFromTop, u"top"},
			{Transition::Kind::SlideFromBottom, u"bottom"},
			{Transition::Kind::Type, u"type"},
			{Transition::Kind::Slam, u"slam"},
			{Transition::Kind::Pop, u"pop"},
			{Transition::Kind::Split, u"split"},
		}};
	} // namespace

	QString transitionKindName(Transition::Kind kind)
	{
		for (auto const& [k, name] : kNames)
		{
			if (k == kind)
			{
				return QString::fromUtf16(name);
			}
		}
		return QStringLiteral("none");
	}

	std::optional<Transition::Kind> transitionKind(QStringView name)
	{
		for (auto const& [kind, kindName] : kNames)
		{
			if (name.compare(QStringView(kindName), Qt::CaseInsensitive) == 0)
			{
				return kind;
			}
		}
		return std::nullopt;
	}

	QVariantMap toVariant(Transition const& transition)
	{
		return {
			{QStringLiteral("kind"), transitionKindName(transition.kind)},
			{QStringLiteral("durationMs"), transition.durationMs},
			{QStringLiteral("charactersPerSecond"), transition.charactersPerSecond},
			{QStringLiteral("delayMs"), transition.delayMs},
			{QStringLiteral("splitAt"), transition.splitAt},
			{QStringLiteral("sound"), transition.sound.toString()},
			{QStringLiteral("soundVolume"), transition.soundVolume},
			{QStringLiteral("soundDelayMs"), transition.soundDelayMs},
		};
	}
} // namespace present::core
