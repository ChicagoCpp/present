#pragma once

#include <QString>
#include <QStringView>
#include <QUrl>
#include <QVariantMap>

#include <optional>

namespace present::core
{
	/// How something comes onto the page: a bullet at its step
	/// (BulletListView.qml), an item of an impact list (ImpactListView.qml),
	/// or a whole slide over the one before it (Slide::entranceTransition,
	/// SlideView.qml). New kinds go at the end of Kind, with a name in
	/// transitionKindName() and a case in the views that play them.
	///
	/// A transition can play a sound as it happens: a "thunk" as a comment
	/// slams onto the page, a "whoosh" as a slide comes in.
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
			Slam,			 ///< drops onto the page from above it, large, and lands with a jolt
			Pop,			 ///< grows from small, overshoots a little, and settles
			/// For whole slides: the slide being left splits in two at splitAt,
			/// and its halves part, the left to the left and the right to the
			/// right, uncovering the new slide behind them, like curtains
			/// opening. Bullets and impact items fade in instead.
			Split,
		};

		Kind kind = Kind::None;
		/// How long it takes, in milliseconds. Not for Type: see charactersPerSecond.
		int durationMs = 500;
		/// Typing speed, for Type.
		double charactersPerSecond = 30.0;
		/// Wait this long before starting, in milliseconds.
		int delayMs = 0;
		/// For Split: where the old slide splits, as a fraction of the page's
		/// width from its left edge (0.5: down the middle).
		double splitAt = 0.5;

		/// A sound to play with it (a file or URL: .wav, .mp3, ...); empty: none.
		/// It plays on the presenter's speakers and, while the Audio Mixer
		/// sends its mix, to the meeting too. Only when the transition plays:
		/// not when a slide is arrived at by going back.
		QUrl sound;
		/// 1 is the sound as recorded; 0 silent.
		double soundVolume = 1.0;
		/// When the sound starts, in milliseconds after the transition starts
		/// moving (after delayMs). E.g. durationMs, for a thunk as a slam lands.
		int soundDelayMs = 0;

		friend bool operator==(Transition const&, Transition const&) = default;
	};

	/// "none", "fade", "left", "right", "top", "bottom", "type", "slam", "pop",
	/// "split".
	QString transitionKindName(Transition::Kind kind);
	/// The kind named `name` (as above, case ignored), if any.
	std::optional<Transition::Kind> transitionKind(QStringView name);

	/// For QML: kind (as named above), durationMs, charactersPerSecond,
	/// delayMs, splitAt, sound (a URL string; empty for none), soundVolume,
	/// soundDelayMs.
	QVariantMap toVariant(Transition const& transition);
} // namespace present::core
