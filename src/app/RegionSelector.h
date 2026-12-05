#pragma once

#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QWidget>

class QScreen;

namespace present::app
{
	/// Full-screen overlay on one monitor: shows a frozen screenshot and lets the
	/// user drag out the rectangle to capture. Deletes itself when closed.
	class RegionSelector : public QWidget
	{
		Q_OBJECT

	public:
		explicit RegionSelector(QScreen* screen);

	signals:
		/// `region` is in the screen's logical pixels, relative to its top-left.
		void selected(QRect const& region);

	protected:
		void paintEvent(QPaintEvent* event) override;
		void mousePressEvent(QMouseEvent* event) override;
		void mouseMoveEvent(QMouseEvent* event) override;
		void mouseReleaseEvent(QMouseEvent* event) override;
		void keyPressEvent(QKeyEvent* event) override;

	private:
		QRect selection() const;

		QPixmap m_screenshot;
		QPoint m_anchor;
		QPoint m_cursor;
		bool m_dragging = false;
	};
} // namespace present::app
