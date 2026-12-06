#pragma once

#include "Common.h"
#include "FrameReader.h"

#include <mutex>

namespace present::vcam
{
	class MediaSource;

	/// The camera's one video stream. Offers 1920x1080 at 30 fps as NV12 or
	/// RGB32, and answers each sample request with the app's latest picture.
	class MediaStream final : public IMFMediaStream2, LiveObject
	{
	public:
		explicit MediaStream(MediaSource* source);
		HRESULT initialize();

		IMFStreamDescriptor* descriptor() const { return m_descriptor.Get(); }
		IMFAttributes* attributes() const { return m_attributes.Get(); }

		/// Called by the source on Start/Stop/Shutdown.
		HRESULT start(PROPVARIANT const& startTime);
		HRESULT stop();
		void shutdown();

		// IUnknown
		STDMETHODIMP QueryInterface(REFIID riid, void** object) override;
		STDMETHODIMP_(ULONG) AddRef() override;
		STDMETHODIMP_(ULONG) Release() override;

		// IMFMediaEventGenerator
		STDMETHODIMP GetEvent(DWORD flags, IMFMediaEvent** event) override;
		STDMETHODIMP BeginGetEvent(IMFAsyncCallback* callback, IUnknown* state) override;
		STDMETHODIMP EndGetEvent(IMFAsyncResult* result, IMFMediaEvent** event) override;
		STDMETHODIMP QueueEvent(
			MediaEventType type, REFGUID extendedType, HRESULT status,
			PROPVARIANT const* value) override;

		// IMFMediaStream
		STDMETHODIMP GetMediaSource(IMFMediaSource** source) override;
		STDMETHODIMP GetStreamDescriptor(IMFStreamDescriptor** descriptor) override;
		STDMETHODIMP RequestSample(IUnknown* token) override;

		// IMFMediaStream2
		STDMETHODIMP SetStreamState(MF_STREAM_STATE state) override;
		STDMETHODIMP GetStreamState(MF_STREAM_STATE* state) override;

	private:
		~MediaStream();
		HRESULT checkShutdown() const;

		std::atomic<ULONG> m_refs{1};
		std::mutex m_lock;
		ComPtr<MediaSource> m_source; ///< dropped on shutdown, breaking the cycle
		ComPtr<IMFMediaEventQueue> m_events;
		ComPtr<IMFStreamDescriptor> m_descriptor;
		ComPtr<IMFAttributes> m_attributes;
		MF_STREAM_STATE m_state = MF_STREAM_STATE_STOPPED;
		GUID m_subtype = MFVideoFormat_NV12;
		LONGLONG m_nextDue = 0;	   ///< when the next sample is due (MFGetSystemTime)
		HANDLE m_timer = nullptr; ///< high-resolution timer for pacing samples
		bool m_shutdown = false;
		FrameReader m_frames;
	};
} // namespace present::vcam
