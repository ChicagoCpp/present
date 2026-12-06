#include "present/core/ScreenCapture.h"

#include <QCoreApplication>

#include <cmath>

namespace present::core
{
	QString describe(ScreenCapture const& capture)
	{
		switch (capture.kind)
		{
		case ScreenCapture::Kind::Unset:
			return QCoreApplication::translate("ScreenCapture", "No source selected");
		case ScreenCapture::Kind::Screen:
			return QCoreApplication::translate("ScreenCapture", "Screen: %1")
				.arg(capture.screenName);
		case ScreenCapture::Kind::Window:
			return QCoreApplication::translate("ScreenCapture", "Window: %1")
				.arg(capture.windowTitle);
		case ScreenCapture::Kind::Region:
			return QCoreApplication::translate("ScreenCapture", "Region of %1 (%2×%3 at %4,%5)")
				.arg(capture.screenName)
				.arg(capture.region.width())
				.arg(capture.region.height())
				.arg(capture.region.x())
				.arg(capture.region.y());
		}
		return {};
	}

	bool sameSource(ScreenCapture const& a, ScreenCapture const& b)
	{
		return a.kind == b.kind && a.screenName == b.screenName && a.windowTitle == b.windowTitle
			   && a.region == b.region;
	}

	qsizetype findWindowByTitle(QStringList const& titles, QString const& wanted)
	{
		if (wanted.isEmpty())
		{
			return -1;
		}
		if (qsizetype const exact = titles.indexOf(wanted); exact >= 0)
		{
			return exact;
		}
		for (qsizetype i = 0; i < titles.size(); ++i)
		{
			if (titles[i].contains(wanted, Qt::CaseInsensitive))
			{
				return i;
			}
		}
		return -1;
	}

	namespace
	{
		int scaled(int value, double factor)
		{
			return int(std::lround(value * factor));
		}

		QSize scaled(QSize const& size, double factor)
		{
			return {scaled(size.width(), factor), scaled(size.height(), factor)};
		}
	} // namespace

	QRect screenAreaInFrame(
		QRect const& screenGeometry, QRect const& virtualGeometry, qreal dpr,
		QSize const& frameSize)
	{
		QRect const wholeFrame(QPoint(0, 0), frameSize);
		QSize const screenInDevicePixels = scaled(screenGeometry.size(), dpr);
		QSize const desktopInDevicePixels = scaled(virtualGeometry.size(), dpr);
		if (frameSize != desktopInDevicePixels || desktopInDevicePixels == screenInDevicePixels)
		{
			return wholeFrame; // the frame is the monitor itself
		}
		// The frame is the whole desktop: find the monitor in it.
		QPoint const offset = screenGeometry.topLeft() - virtualGeometry.topLeft();
		return QRect(QPoint(scaled(offset.x(), dpr), scaled(offset.y(), dpr)), screenInDevicePixels)
			.intersected(wholeFrame);
	}

	QRect regionInFrame(QRect const& region, QSize const& screenSize, QRect const& screenArea)
	{
		if (region.isEmpty() || screenSize.isEmpty() || screenArea.isEmpty())
		{
			return {};
		}
		double const sx = double(screenArea.width()) / screenSize.width();
		double const sy = double(screenArea.height()) / screenSize.height();
		QRect const mapped(
			screenArea.topLeft() + QPoint(scaled(region.left(), sx), scaled(region.top(), sy)),
			QSize(scaled(region.width(), sx), scaled(region.height(), sy)));
		return mapped.intersected(screenArea);
	}
} // namespace present::core
