#pragma once

#include <QRectF>
#include <QSizeF>

namespace present::core
{
	/// The slide page's aspect ratio. Displays of any other shape letterbox the
	/// page, so the layout looks the same on a 4:3 projector and a 16:9 monitor.
	inline constexpr double kPageAspectRatio = 16.0 / 9.0;

	/// Where an element sits on a slide, in fractions of the page: (0, 0) is the
	/// top-left corner and (1, 1) the bottom-right, so {0.5, 0, 0.5, 1} is the
	/// right half. Fractions keep a layout independent of display resolution.
	struct PageRect
	{
		double x = 0.0;
		double y = 0.0;
		double width = 1.0;
		double height = 1.0;

		/// This rectangle in pixels on a page of `pageSize`.
		QRectF toPixels(QSizeF const& pageSize) const
		{
			return {
				x * pageSize.width(), y * pageSize.height(), width * pageSize.width(),
				height * pageSize.height()};
		}

		/// As a QRectF still in fractions (for QML, where a rect is the natural type).
		QRectF toRectF() const { return {x, y, width, height}; }

		friend bool operator==(PageRect const&, PageRect const&) = default;
	};
} // namespace present::core
