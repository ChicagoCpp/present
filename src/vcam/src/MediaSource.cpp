#include "MediaSource.h"

#include "MediaStream.h"

#include <new>

namespace present::vcam
{
	HRESULT MediaSource::create(MediaSource** result)
	{
		if (!result)
			return E_POINTER;
		ComPtr<MediaSource> source;
		source.Attach(new (std::nothrow) MediaSource());
		if (!source)
			return E_OUTOFMEMORY;
		if (HRESULT const hr = source->initialize(); FAILED(hr))
		{
			log(L"media source initialization failed: 0x%08lx", hr);
			source->Shutdown();
			return hr;
		}
		*result = source.Detach();
		return S_OK;
	}

	HRESULT MediaSource::initialize()
	{
		HRESULT hr = MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET);
		m_mfStarted = SUCCEEDED(hr);
		if (SUCCEEDED(hr))
			hr = MFCreateEventQueue(&m_events);
		if (SUCCEEDED(hr))
			hr = MFCreateAttributes(&m_attributes, 1);
		if (SUCCEEDED(hr))
		{
			m_stream.Attach(new (std::nothrow) MediaStream(this));
			hr = m_stream ? m_stream->initialize() : E_OUTOFMEMORY;
		}
		if (SUCCEEDED(hr))
		{
			IMFStreamDescriptor* streams[] = {m_stream->descriptor()};
			hr = MFCreatePresentationDescriptor(1, streams, &m_presentation);
		}
		if (SUCCEEDED(hr))
			hr = m_presentation->SelectStream(0);
		return hr;
	}

	MediaSource::~MediaSource()
	{
		if (m_mfStarted)
			MFShutdown();
	}

	HRESULT MediaSource::checkShutdown() const
	{
		return m_shutdown ? MF_E_SHUTDOWN : S_OK;
	}

	// IUnknown

	STDMETHODIMP MediaSource::QueryInterface(REFIID riid, void** object)
	{
		if (!object)
			return E_POINTER;
		if (riid == __uuidof(IUnknown) || riid == __uuidof(IMFMediaEventGenerator) ||
			riid == __uuidof(IMFMediaSource) || riid == __uuidof(IMFMediaSourceEx))
		{
			*object = static_cast<IMFMediaSourceEx*>(this);
		}
		else if (riid == __uuidof(IMFGetService))
		{
			*object = static_cast<IMFGetService*>(this);
		}
		else if (riid == __uuidof(IKsControl))
		{
			*object = static_cast<IKsControl*>(this);
		}
		else
		{
			*object = nullptr;
			return E_NOINTERFACE;
		}
		AddRef();
		return S_OK;
	}

	STDMETHODIMP_(ULONG) MediaSource::AddRef()
	{
		return ++m_refs;
	}

	STDMETHODIMP_(ULONG) MediaSource::Release()
	{
		ULONG const refs = --m_refs;
		if (refs == 0)
			delete this;
		return refs;
	}

	// IMFMediaEventGenerator

	STDMETHODIMP MediaSource::GetEvent(DWORD flags, IMFMediaEvent** event)
	{
		ComPtr<IMFMediaEventQueue> events;
		{
			std::lock_guard lock(m_lock);
			if (HRESULT const hr = checkShutdown(); FAILED(hr))
				return hr;
			events = m_events;
		}
		return events->GetEvent(flags, event); // may block: not under the lock
	}

	STDMETHODIMP MediaSource::BeginGetEvent(IMFAsyncCallback* callback, IUnknown* state)
	{
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		return m_events->BeginGetEvent(callback, state);
	}

	STDMETHODIMP MediaSource::EndGetEvent(IMFAsyncResult* result, IMFMediaEvent** event)
	{
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		return m_events->EndGetEvent(result, event);
	}

	STDMETHODIMP MediaSource::QueueEvent(
		MediaEventType type, REFGUID extendedType, HRESULT status, PROPVARIANT const* value)
	{
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		return m_events->QueueEventParamVar(type, extendedType, status, value);
	}

	// IMFMediaSource

	STDMETHODIMP MediaSource::GetCharacteristics(DWORD* characteristics)
	{
		if (!characteristics)
			return E_POINTER;
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		*characteristics = MFMEDIASOURCE_IS_LIVE;
		return S_OK;
	}

	STDMETHODIMP MediaSource::CreatePresentationDescriptor(IMFPresentationDescriptor** descriptor)
	{
		if (!descriptor)
			return E_POINTER;
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		return m_presentation->Clone(descriptor);
	}

	STDMETHODIMP MediaSource::Start(
		IMFPresentationDescriptor* descriptor, GUID const* timeFormat, PROPVARIANT const*)
	{
		if (!descriptor)
			return E_INVALIDARG;
		if (timeFormat && *timeFormat != GUID_NULL)
			return MF_E_UNSUPPORTED_TIME_FORMAT;

		ComPtr<MediaStream> stream;
		{
			std::lock_guard lock(m_lock);
			if (HRESULT const hr = checkShutdown(); FAILED(hr))
				return hr;
			stream = m_stream;
		}

		BOOL selected = FALSE;
		ComPtr<IMFStreamDescriptor> streamDescriptor;
		HRESULT hr = descriptor->GetStreamDescriptorByIndex(0, &selected, &streamDescriptor);
		if (FAILED(hr))
			return hr;

		PROPVARIANT startTime;
		PropVariantInit(&startTime);
		startTime.vt = VT_I8;
		startTime.hVal.QuadPart = MFGetSystemTime();

		if (selected)
		{
			bool announced = false;
			{
				std::lock_guard lock(m_lock);
				announced = m_streamAnnounced;
				m_streamAnnounced = true;
			}
			hr = m_events->QueueEventParamUnk(
				announced ? MEUpdatedStream : MENewStream, GUID_NULL, S_OK,
				static_cast<IMFMediaStream2*>(stream.Get()));
			if (SUCCEEDED(hr))
				hr = stream->start(startTime);
		}
		if (SUCCEEDED(hr))
			hr = m_events->QueueEventParamVar(MESourceStarted, GUID_NULL, S_OK, &startTime);
		if (FAILED(hr))
			log(L"Start failed: 0x%08lx", hr);
		return hr;
	}

	STDMETHODIMP MediaSource::Stop()
	{
		ComPtr<MediaStream> stream;
		{
			std::lock_guard lock(m_lock);
			if (HRESULT const hr = checkShutdown(); FAILED(hr))
				return hr;
			stream = m_stream;
		}
		HRESULT hr = stream->stop();
		if (SUCCEEDED(hr))
			hr = m_events->QueueEventParamVar(MESourceStopped, GUID_NULL, S_OK, nullptr);
		return hr;
	}

	STDMETHODIMP MediaSource::Pause()
	{
		return MF_E_INVALID_STATE_TRANSITION; // a live camera can't pause
	}

	STDMETHODIMP MediaSource::Shutdown()
	{
		ComPtr<MediaStream> stream;
		{
			std::lock_guard lock(m_lock);
			if (m_shutdown)
				return MF_E_SHUTDOWN;
			m_shutdown = true;
			if (m_events)
				m_events->Shutdown();
			stream.Swap(m_stream);
		}
		if (stream)
			stream->shutdown();
		log(L"media source shut down");
		return S_OK;
	}

	// IMFMediaSourceEx

	STDMETHODIMP MediaSource::GetSourceAttributes(IMFAttributes** attributes)
	{
		if (!attributes)
			return E_POINTER;
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		return m_attributes.CopyTo(attributes);
	}

	STDMETHODIMP MediaSource::GetStreamAttributes(DWORD streamId, IMFAttributes** attributes)
	{
		if (!attributes)
			return E_POINTER;
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		if (streamId != 0)
			return MF_E_INVALIDSTREAMNUMBER;
		*attributes = m_stream->attributes();
		(*attributes)->AddRef();
		return S_OK;
	}

	STDMETHODIMP MediaSource::SetD3DManager(IUnknown*)
	{
		return S_OK; // samples are in system memory
	}

	// IMFGetService

	STDMETHODIMP MediaSource::GetService(REFGUID, REFIID, LPVOID* object)
	{
		if (object)
			*object = nullptr;
		return MF_E_UNSUPPORTED_SERVICE;
	}

	// IKsControl

	STDMETHODIMP MediaSource::KsProperty(PKSPROPERTY, ULONG, LPVOID, ULONG, ULONG* bytesReturned)
	{
		if (bytesReturned)
			*bytesReturned = 0;
		return HRESULT_FROM_WIN32(ERROR_SET_NOT_FOUND);
	}

	STDMETHODIMP MediaSource::KsMethod(PKSMETHOD, ULONG, LPVOID, ULONG, ULONG* bytesReturned)
	{
		if (bytesReturned)
			*bytesReturned = 0;
		return HRESULT_FROM_WIN32(ERROR_SET_NOT_FOUND);
	}

	STDMETHODIMP MediaSource::KsEvent(PKSEVENT, ULONG, LPVOID, ULONG, ULONG* bytesReturned)
	{
		if (bytesReturned)
			*bytesReturned = 0;
		return HRESULT_FROM_WIN32(ERROR_SET_NOT_FOUND);
	}
} // namespace present::vcam
