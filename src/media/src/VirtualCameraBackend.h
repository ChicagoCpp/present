#pragma once

#include <QString>

#include <memory>

class QImage;

namespace present::media
{
	/// The platform part of VirtualCamera. One implementation is compiled in:
	/// VirtualCameraWindows.cpp, or VirtualCameraNone.cpp elsewhere.
	class VirtualCameraBackend
	{
	public:
		virtual ~VirtualCameraBackend() = default;

		/// nullptr where there's no virtual camera.
		static std::unique_ptr<VirtualCameraBackend> create();

		/// Creates the camera. Returns an error message, empty on success.
		virtual QString start() = 0;
		virtual void stop() = 0;

		/// Tells the camera present is still there, connecting to it first if an
		/// app has started using it. Returns whether it is connected.
		virtual bool keepAlive() = 0;

		/// Copies `picture` (present::vcam::kWidth x kHeight, Format_RGB32) to the
		/// camera, if connected.
		virtual void write(QImage const& picture) = 0;
	};
} // namespace present::media
