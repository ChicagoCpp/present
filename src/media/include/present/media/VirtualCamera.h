#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QThread>
#include <QTimer>
#include <QVideoFrame>

#include <memory>

namespace present::media
{
	class VirtualCameraBackend;

	/// Shows pictures on a virtual camera named "present" that meeting apps
	/// (Zoom, Meet, Teams) can pick, so a slide's video reaches them at full
	/// frame rate rather than through low-rate screen sharing.
	///
	/// Windows only so far: present's own camera, installed once with
	/// scripts/register_vcam.ps1. The camera exists while this object is
	/// running and disappears when it stops or present exits.
	class VirtualCamera : public QObject
	{
		Q_OBJECT
		Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)

	public:
		explicit VirtualCamera(QObject* parent = nullptr);
		~VirtualCamera() override;

		/// Whether this build has a virtual camera at all (false off Windows).
		static bool isAvailable();

		bool isRunning() const;

		/// `image` scaled to fit `size` without distortion, centred on black.
		static QImage fitToFrame(QImage const& image, QSize size);

	public slots:
		/// Creates the camera. On failure emits error() and returns false.
		bool start();
		void stop();
		/// Shows `frame` on the camera from now on; an invalid frame shows black.
		void showFrame(QVideoFrame const& frame);

	signals:
		void runningChanged();
		void error(QString const& message);

	private:
		void keepAlive();
		void publish();
		void converted(QImage const& picture);

		std::unique_ptr<VirtualCameraBackend> m_backend;
		QTimer m_keepAlive;
		QTimer m_throttle; ///< publishes a frame that came too soon, once it's time
		QThread m_thread;				   ///< converts frames to camera pictures
		std::unique_ptr<QObject> m_worker; ///< lives on m_thread; runs the conversions
		QVideoFrame m_frame; ///< the latest frame, converted only when an app is watching
		QElapsedTimer m_sincePublish;
		bool m_running = false;
		bool m_attached = false;	///< the camera's shared memory is open
		bool m_converting = false;	///< a conversion is running on m_thread
		bool m_morePending = false; ///< a newer frame arrived during it
	};
} // namespace present::media
