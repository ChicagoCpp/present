#pragma once

#include "present/core/ScreenCapture.h"

#include <QImage>
#include <QList>
#include <QMediaCaptureSession>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QSize>
#include <QTimer>
#include <QVariantList>
#include <QVideoFrame>

#include <optional>

class QScreen;
class QScreenCapture;
class QVideoSink;
class QWindowCapture;

namespace present::core
{
	class Presentation;
	class SlideNavigator;
} // namespace present::core

namespace present::capture
{
	/// Runs the live capture for the current slide's ScreenCapture element.
	///
	/// Every view of the current slide (editor canvas, full-screen show) shows
	/// the same capture, so there is exactly one capture session. Its frames are
	/// fanned out to each registered QVideoSink (a QML VideoOutput's sink), and
	/// a still image is emitted for remote viewers: once when the slide's
	/// capture starts, then once per second.
	///
	/// QML uses the invokable methods to list sources and to change the current
	/// slide's source; those changes go through the Presentation model, so they
	/// are undoable/saveable like any other edit.
	class CaptureManager : public QObject
	{
		Q_OBJECT
		Q_PROPERTY(bool active READ isActive NOTIFY stateChanged)
		Q_PROPERTY(QString status READ status NOTIFY stateChanged)
		Q_PROPERTY(QSize frameSize READ frameSize NOTIFY frameGeometryChanged)
		Q_PROPERTY(QRect cropRect READ cropRect NOTIFY frameGeometryChanged)

	public:
		CaptureManager(
			core::Presentation* presentation, core::SlideNavigator* navigator,
			QObject* parent = nullptr);
		~CaptureManager() override;

		/// True while frames are arriving.
		bool isActive() const;
		/// Why there is no picture (e.g. "Window not found: …"); empty when active.
		QString status() const;
		/// Size of the captured frames, in pixels.
		QSize frameSize() const;
		/// The part of each frame to show, in frame pixels; null means all of it.
		QRect cropRect() const;

		/// [{name, label}] for each monitor.
		Q_INVOKABLE QVariantList screens() const;
		/// [{title}] for each window the OS lets us capture.
		Q_INVOKABLE QVariantList windows() const;

		/// Register a QML VideoOutput's videoSink to receive frames.
		Q_INVOKABLE void addVideoSink(QObject* sink);

		// Edit the current slide's capture element.
		Q_INVOKABLE void addToCurrentSlide();
		Q_INVOKABLE void removeFromCurrentSlide();
		Q_INVOKABLE void useScreen(QString const& screenName);
		Q_INVOKABLE void useWindow(QString const& title);
		/// Asks the UI to let the user drag out a rectangle on that screen; the UI
		/// answers by calling useRegion().
		Q_INVOKABLE void requestRegion(QString const& screenName);
		void useRegion(QString const& screenName, QRect const& region);

	signals:
		void stateChanged();
		void frameGeometryChanged();
		void regionSelectionRequested(QString const& screenName);
		/// A still of what is being shown (already cropped); a null image means
		/// the current slide shows no capture.
		void snapshot(QImage const& image);

	private:
		void assign(core::ScreenCapture const& capture);
		void rebind();
		void start(core::ScreenCapture const& capture);
		void startScreenCapture(QScreen* source);
		void onScreenCaptureError(QString const& message);
		void stop();
		void setStatus(QString const& status);
		void onFrame(QVideoFrame const& frame);
		void emitSnapshot();

		QPointer<core::Presentation> m_presentation;
		QPointer<core::SlideNavigator> m_navigator;

		QMediaCaptureSession m_session;
		QVideoSink* m_sink = nullptr; ///< the session's own sink; fans out from here
		QScreenCapture* m_screenCapture = nullptr;
		QWindowCapture* m_windowCapture = nullptr;
		QList<QPointer<QVideoSink>> m_viewSinks;

		std::optional<core::ScreenCapture> m_bound; ///< what is currently being captured
		QPointer<QScreen> m_screen; ///< Screen / Region: the monitor the slide wants to show
		QString m_status;
		QVideoFrame m_lastFrame;
		QSize m_frameSize;
		QRect m_cropRect;
		bool m_snapshotPending = false;
		QTimer m_snapshotTimer;
	};
} // namespace present::capture
