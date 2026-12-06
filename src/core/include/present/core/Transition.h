#pragma once

#include <QString>
#include <QStringView>
#include <QVariantMap>

#include <optional>

namespace present::core
{
	/// How something comes onto the page: a bullet at its step
	/// (BulletListView.qml), or a whole slide over the one before it
	/// (Slide::entranceTransition, SlideView.qml). New kinds go at the end of
	/// Kind, with a name in transitionKindName() and a case in the views that
	/// play them.
	struct Transition
	{
		enum class Kind
		{
			None,			 ///< just appears
			Fade,			 ///< fades in
			SlideFromLeft,	 ///< slides in from the page's left edge
			SlideFromRight,	 ///< ... right edge
			SlideFromTop,	 ///< ... top edge
			SlideFromBottom, ///< ... bottom edge
			Type,			 ///< appears a character at a time, as if typed
		};

		Kind kind = Kind::None;
		/// How long it takes, in milliseconds. Not for Type: see charactersPerSecond.
		int durationMs = 500;
		/// Typing speed, for Type.
		double charactersPerSecond = 30.0;
		/// Wait this long before starting, in milliseconds.
		int delayMs = 0;

		friend bool operator==(Transition const&, Transition const&) = default;
	};

	/// "none", "fade", "left", "right", "top", "bottom", "type".
	QString transitionKindName(Transition::Kind kind);
	/// The kind named `name` (as above, case ignored), if any.
	std::optional<Transition::Kind> transitionKind(QStringView name);

	/// For QML: kind (as named above), durationMs, charactersPerSecond, delayMs.
	QVariantMap toVariant(Transition const& transition);
} // namespace present::core
