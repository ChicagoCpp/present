#pragma once

#include "Common.h"

#include <mutex>

namespace present::vcam
{
	class MediaStream;

	/// The camera as Frame Server sees it: a live media source with one video
	/// stream. Frame Server creates it through Activator and shares it between
	/// every app that opens the camera.
	class MediaSource final : public IMFMediaSourceEx, public IMFGetService, public IKsControl, LiveObject
	{
	public:
		static HRESULT create(MediaSource** result);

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

		// IMFMediaSource
		STDMETHODIMP GetCharacteristics(DWORD* characteristics) override;
		STDMETHODIMP CreatePresentationDescriptor(IMFPresentationDescriptor** descriptor) override;
		STDMETHODIMP Start(
			IMFPresentationDescriptor* descriptor, GUID const* timeFormat,
			PROPVARIANT const* startPosition) override;
		STDMETHODIMP Stop() override;
		STDMETHODIMP Pause() override;
		STDMETHODIMP Shutdown() override;

		// IMFMediaSourceEx
		STDMETHODIMP GetSourceAttributes(IMFAttributes** attributes) override;
		STDMETHODIMP GetStreamAttributes(DWORD streamId, IMFAttributes** attributes) override;
		STDMETHODIMP SetD3DManager(IUnknown* manager) override;

		// IMFGetService
		STDMETHODIMP GetService(REFGUID service, REFIID riid, LPVOID* object) override;

		// IKsControl: Frame Server asks cameras for KS properties; we have none.
		STDMETHODIMP KsProperty(
			PKSPROPERTY property, ULONG propertyLength, LPVOID data, ULONG dataLength,
			ULONG* bytesReturned) override;
		STDMETHODIMP KsMethod(
			PKSMETHOD method, ULONG methodLength, LPVOID data, ULONG dataLength,
			ULONG* bytesReturned) override;
		STDMETHODIMP KsEvent(
			PKSEVENT event, ULONG eventLength, LPVOID data, ULONG dataLength,
			ULONG* bytesReturned) override;

	private:
		MediaSource() = default;
		~MediaSource();
		HRESULT initialize();
		HRESULT checkShutdown() const;

		std::atomic<ULONG> m_refs{1};
		std::mutex m_lock;
		bool m_mfStarted = false;
		bool m_shutdown = false;
		bool m_streamAnnounced = false; ///< MENewStream sent; later starts send MEUpdatedStream
		ComPtr<IMFMediaEventQueue> m_events;
		ComPtr<IMFAttributes> m_attributes;
		ComPtr<IMFPresentationDescriptor> m_presentation;
		ComPtr<MediaStream> m_stream;
	};
} // namespace present::vcam
