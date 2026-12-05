#include "RegionSelector.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>

namespace present::app
{
	RegionSelector::RegionSelector(QScreen* screen)
		: QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool)
		, m_screenshot(screen->grabWindow(0)) // grab *before* we cover the screen
	{
		setAttribute(Qt::WA_DeleteOnClose);
		setCursor(Qt::CrossCursor);
		setMouseTracking(true);
		setScreen(screen);
		setGeometry(screen->geometry());
	}

	QRect RegionSelector::selection() const
	{
		return QRect(m_anchor, m_cursor).normalized();
	}

	void RegionSelector::paintEvent(QPaintEvent*)
	{
		QPainter painter(this);
		painter.drawPixmap(rect(), m_screenshot);
		painter.fillRect(rect(), QColor(0, 0, 0, 120)); // dim everything...

		QRect const sel = selection();
		if (m_dragging && !sel.isEmpty())
		{
			// ...except the selection, drawn at full brightness.
			QRectF const source(
				sel.topLeft() * m_screenshot.devicePixelRatio(),
				sel.size() * m_screenshot.devicePixelRatio());
			painter.drawPixmap(sel, m_screenshot, source);
			painter.setPen(QPen(QColor(0x3d, 0xae, 0xe9), 2));
			painter.drawRect(sel.adjusted(0, 0, -1, -1));
			painter.setPen(Qt::white);
			painter.drawText(
				sel.bottomLeft() + QPoint(4, 18),
				QStringLiteral("%1 × %2").arg(sel.width()).arg(sel.height()));
		}

		painter.setPen(Qt::white);
		painter.drawText(
			rect().adjusted(0, 24, 0, 0), Qt::AlignHCenter | Qt::AlignTop,
			tr("Drag to select the region to show  ·  Esc to cancel"));
	}

	void RegionSelector::mousePressEvent(QMouseEvent* event)
	{
		if (event->button() == Qt::LeftButton)
		{
			m_anchor = m_cursor = event->position().toPoint();
			m_dragging = true;
			update();
		}
	}

	void RegionSelector::mouseMoveEvent(QMouseEvent* event)
	{
		m_cursor = event->position().toPoint();
		if (m_dragging)
		{
			update();
		}
	}

	void RegionSelector::mouseReleaseEvent(QMouseEvent* event)
	{
		if (event->button() != Qt::LeftButton || !m_dragging)
		{
			return;
		}
		m_dragging = false;
		QRect const sel = selection();
		if (sel.width() >= 8 && sel.height() >= 8) // ignore accidental clicks
		{
			emit selected(sel);
			close();
		}
		update();
	}

	void RegionSelector::keyPressEvent(QKeyEvent* event)
	{
		if (event->key() == Qt::Key_Escape)
		{
			close();
		}
	}
} // namespace present::app
