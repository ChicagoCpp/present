#pragma once

#include <QObject>
#include <QString>

namespace present::core
{
	class Presentation;
	class SlideNavigator;

	/// What the Scheme command palette's code can call: a small set of
	/// procedures that act on the open deck, so a Scheme expression can change
	/// the deck the presenter is looking at.
	///
	/// The worker runs Scheme (see SchemeProcess.h), so a request that needs to
	/// touch the deck is sent as a call to this object:
	///
	///   (present-slide-background-color! "#ff4509")
	///
	/// The palette notices a request that calls into `present-` procedures,
	/// makes those calls here, and returns their results as the request's
	/// value. That keeps the Scheme side free of any deck API of its own.
	class SchemeBridge : public QObject
	{
		Q_OBJECT

	public:
		explicit SchemeBridge(SlideNavigator* navigator, Presentation* presentation,
							  QObject* parent = nullptr);

		/// Sets the current slide's background to `color`, a colour name
		/// ("white") or a hex colour ("#ff4509", "ff4509"). Returns false when
		/// the colour isn't one, or there's no slide.
		///
		/// The slide keeps the template's gradient or image settings otherwise:
		/// this changes the colour only, and only this slide.
		Q_INVOKABLE bool setSlideBackgroundColor(QString const& color);

		/// The current slide's background colour, as set (or the template's).
		Q_INVOKABLE QString slideBackgroundColor() const;

	signals:
		/// The deck changed through the bridge (the editor rereads the slide).
		void changed();

	private:
		SlideNavigator* m_navigator;
		Presentation* m_presentation;
	};
} // namespace present::core
