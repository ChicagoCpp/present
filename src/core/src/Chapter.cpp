#include "present/core/Chapter.h"

namespace present::core
{
	QStringList defaultChapterColors()
	{
		return {
			QStringLiteral("#3b82f6"), // blue
			QStringLiteral("#f59e0b"), // amber
			QStringLiteral("#10b981"), // emerald
			QStringLiteral("#f43f5e"), // rose
			QStringLiteral("#8b5cf6"), // violet
			QStringLiteral("#06b6d4"), // cyan
			QStringLiteral("#f97316"), // orange
			QStringLiteral("#84cc16"), // lime
		};
	}

	QVariantMap toVariant(ChapterIndexState const& state, QString const& fallbackFontFamily)
	{
		ChapterIndex const& look = state.look;
		TextStyle style = look.style;
		if (state.opening)
		{
			style.size = look.openingSize;
		}
		QStringList entries;
		for (ChapterIndexEntry const& entry : state.entries)
		{
			entries.append(entry.label);
		}
		return {
			{QStringLiteral("bounds"), (state.opening ? look.openingBounds : look.bounds).toRectF()},
			{QStringLiteral("style"), toVariant(style, fallbackFontFamily)},
			{QStringLiteral("highlightColor"), look.highlightColor.isEmpty() ? state.color : look.highlightColor},
			{QStringLiteral("highlightTextColor"), look.highlightTextColor},
			{QStringLiteral("cornerRadius"), look.cornerRadius},
			{QStringLiteral("panel"), toVariant(look.panel)},
			{QStringLiteral("animationMs"), look.animationMs},
			{QStringLiteral("entries"), entries},
			{QStringLiteral("current"), state.current},
			{QStringLiteral("opening"), state.opening},
			{QStringLiteral("chapter"), state.chapterNumber},
		};
	}
} // namespace present::core
