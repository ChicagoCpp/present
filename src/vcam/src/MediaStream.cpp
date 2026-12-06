#include "MediaStream.h"

#include "MediaSource.h"

#include <array>

namespace present::vcam
{
	namespace
	{
		constexpr LONGLONG kFrameDuration = 10'000'000 / kFramesPerSecond; // 100 ns units

		HRESULT makeMediaType(GUID const& subtype, IMFMediaType** result)
		{
			ComPtr<IMFMediaType> type;
			HRESULT hr = MFCreateMediaType(&type);
			if (SUCCEEDED(hr))
				hr = type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
			if (SUCCEEDED(hr))
				hr = type->SetGUID(MF_MT_SUBTYPE, subtype);
			if (SUCCEEDED(hr))
				hr = MFSetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, kWidth, kHeight);
			if (SUCCEEDED(hr))
				hr = MFSetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, kFramesPerSecond, 1);
			if (SUCCEEDED(hr))
				hr = MFSetAttributeRatio(type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
			if (SUCCEEDED(hr))
				hr = type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
			if (SUCCEEDED(hr))
				hr = type->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE);
			if (SUCCEEDED(hr))
				hr = type->SetUINT32(MF_MT_FIXED_SIZE_SAMPLES, TRUE);
			if (SUCCEEDED(hr))
				hr = type->SetUINT32(MF_MT_SAMPLE_SIZE, FrameReader::bytesFor(subtype));
			if (SUCCEEDED(hr))
				hr = type->SetUINT32(
					MF_MT_DEFAULT_STRIDE, subtype == MFVideoFormat_NV12 ? UINT32(kWidth)
																	   : UINT32(kStride));
			if (SUCCEEDED(hr))
				*result = type.Detach();
			return hr;
		}
	} // namespace

	MediaStream::MediaStream(MediaSource* source)
		: m_source(source)
	{
	}

	MediaStream::~MediaStream()
	{
		if (m_timer)
			CloseHandle(m_timer);
	}

	HRESULT MediaStream::initialize()
	{
		m_timer = CreateWaitableTimerExW(
			nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
		HRESULT hr = MFCreateEventQueue(&m_events);
		std::array<ComPtr<IMFMediaType>, 2> types;
		if (SUCCEEDED(hr))
			hr = makeMediaType(MFVideoFormat_NV12, &types[0]);
		if (SUCCEEDED(hr))
			hr = makeMediaType(MFVideoFormat_RGB32, &types[1]);
		if (FAILED(hr))
			return hr;

		IMFMediaType* raw[] = {types[0].Get(), types[1].Get()};
		hr = MFCreateStreamDescriptor(0, DWORD(std::size(raw)), raw, &m_descriptor);
		ComPtr<IMFMediaTypeHandler> handler;
		if (SUCCEEDED(hr))
			hr = m_descriptor->GetMediaTypeHandler(&handler);
		if (SUCCEEDED(hr))
			hr = handler->SetCurrentMediaType(raw[0]);
		if (SUCCEEDED(hr))
			hr = m_descriptor.As(&m_attributes);

		// What Frame Server needs to know to treat the stream as a shareable
		// colour camera.
		if (SUCCEEDED(hr))
			hr = m_attributes->SetGUID(MF_DEVICESTREAM_STREAM_CATEGORY, kPinCategoryVideoCapture);
		if (SUCCEEDED(hr))
			hr = m_attributes->SetUINT32(MF_DEVICESTREAM_STREAM_ID, 0);
		if (SUCCEEDED(hr))
			hr = m_attributes->SetUINT32(MF_DEVICESTREAM_FRAMESERVER_SHARED, 1);
		if (SUCCEEDED(hr))
			hr = m_attributes->SetUINT32(
				MF_DEVICESTREAM_ATTRIBUTE_FRAMESOURCE_TYPES, MFFrameSourceTypes_Color);
		return hr;
	}

	HRESULT MediaStream::start(PROPVARIANT const& startTime)
	{
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;

		// The client picks a format through the descriptor's type handler.
		ComPtr<IMFMediaTypeHandler> handler;
		ComPtr<IMFMediaType> type;
		if (SUCCEEDED(m_descriptor->GetMediaTypeHandler(&handler)) &&
			SUCCEEDED(handler->GetCurrentMediaType(&type)))
		{
			type->GetGUID(MF_MT_SUBTYPE, &m_subtype);
		}
		m_state = MF_STREAM_STATE_RUNNING;
		log(L"stream started (%s)", m_subtype == MFVideoFormat_NV12 ? L"NV12" : L"RGB32");
		return m_events->QueueEventParamVar(MEStreamStarted, GUID_NULL, S_OK, &startTime);
	}

	HRESULT MediaStream::stop()
	{
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		m_state = MF_STREAM_STATE_STOPPED;
		return m_events->QueueEventParamVar(MEStreamStopped, GUID_NULL, S_OK, nullptr);
	}

	void MediaStream::shutdown()
	{
		std::lock_guard lock(m_lock);
		if (m_shutdown)
			return;
		m_shutdown = true;
		if (m_events)
			m_events->Shutdown();
		m_source.Reset();
	}

	HRESULT MediaStream::checkShutdown() const
	{
		return m_shutdown ? MF_E_SHUTDOWN : S_OK;
	}

	// IUnknown

	STDMETHODIMP MediaStream::QueryInterface(REFIID riid, void** object)
	{
		if (!object)
			return E_POINTER;
		if (riid == __uuidof(IUnknown) || riid == __uuidof(IMFMediaEventGenerator) ||
			riid == __uuidof(IMFMediaStream) || riid == __uuidof(IMFMediaStream2))
		{
			*object = static_cast<IMFMediaStream2*>(this);
			AddRef();
			return S_OK;
		}
		*object = nullptr;
		return E_NOINTERFACE;
	}

	STDMETHODIMP_(ULONG) MediaStream::AddRef()
	{
		return ++m_refs;
	}

	STDMETHODIMP_(ULONG) MediaStream::Release()
	{
		ULONG const refs = --m_refs;
		if (refs == 0)
			delete this;
		return refs;
	}

	// IMFMediaEventGenerator: delegated to the event queue, which is thread-safe.

	STDMETHODIMP MediaStream::GetEvent(DWORD flags, IMFMediaEvent** event)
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

	STDMETHODIMP MediaStream::BeginGetEvent(IMFAsyncCallback* callback, IUnknown* state)
	{
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		return m_events->BeginGetEvent(callback, state);
	}

	STDMETHODIMP MediaStream::EndGetEvent(IMFAsyncResult* result, IMFMediaEvent** event)
	{
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		return m_events->EndGetEvent(result, event);
	}

	STDMETHODIMP MediaStream::QueueEvent(
		MediaEventType type, REFGUID extendedType, HRESULT status, PROPVARIANT const* value)
	{
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		return m_events->QueueEventParamVar(type, extendedType, status, value);
	}

	// IMFMediaStream

	STDMETHODIMP MediaStream::GetMediaSource(IMFMediaSource** source)
	{
		if (!source)
			return E_POINTER;
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		*source = static_cast<IMFMediaSourceEx*>(m_source.Get());
		(*source)->AddRef();
		return S_OK;
	}

	STDMETHODIMP MediaStream::GetStreamDescriptor(IMFStreamDescriptor** descriptor)
	{
		if (!descriptor)
			return E_POINTER;
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		return m_descriptor.CopyTo(descriptor);
	}

	STDMETHODIMP MediaStream::RequestSample(IUnknown* token)
	{
		// Pace to the frame rate in case a client asks as fast as it can: each
		// sample is due one frame after the previous one was due. Sleep() would
		// round up to the 15.6 ms system tick (~21 fps), so wait on a
		// high-resolution timer instead.
		LONGLONG wait = 0;
		{
			std::lock_guard lock(m_lock);
			LONGLONG const now = MFGetSystemTime();
			if (m_nextDue == 0 || now - m_nextDue > kFrameDuration)
			{
				m_nextDue = now; // first sample, or we fell behind: don't try to catch up
			}
			wait = m_nextDue - now;
			m_nextDue += kFrameDuration;
		}
		if (wait > 0)
		{
			LARGE_INTEGER due;
			due.QuadPart = -wait; // relative, in 100 ns units
			if (m_timer && SetWaitableTimer(m_timer, &due, 0, nullptr, nullptr, FALSE))
				WaitForSingleObject(m_timer, INFINITE);
			else
				Sleep(DWORD(wait / 10'000));
		}

		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		if (m_state != MF_STREAM_STATE_RUNNING)
			return MF_E_INVALIDREQUEST;

		DWORD const bytes = FrameReader::bytesFor(m_subtype);
		ComPtr<IMFSample> sample;
		ComPtr<IMFMediaBuffer> buffer;
		HRESULT hr = MFCreateSample(&sample);
		if (SUCCEEDED(hr))
			hr = MFCreateMemoryBuffer(bytes, &buffer);
		BYTE* data = nullptr;
		if (SUCCEEDED(hr))
			hr = buffer->Lock(&data, nullptr, nullptr);
		if (SUCCEEDED(hr))
		{
			m_frames.render(m_subtype, data);
			buffer->Unlock();
			hr = buffer->SetCurrentLength(bytes);
		}
		if (SUCCEEDED(hr))
			hr = sample->AddBuffer(buffer.Get());
		LONGLONG const now = MFGetSystemTime();
		if (SUCCEEDED(hr))
			hr = sample->SetSampleTime(now);
		if (SUCCEEDED(hr))
			hr = sample->SetSampleDuration(kFrameDuration);
		if (SUCCEEDED(hr) && token)
			hr = sample->SetUnknown(MFSampleExtension_Token, token);
		if (SUCCEEDED(hr))
			hr = m_events->QueueEventParamUnk(MEMediaSample, GUID_NULL, S_OK, sample.Get());
		if (FAILED(hr))
			log(L"RequestSample failed: 0x%08lx", hr);
		return hr;
	}

	// IMFMediaStream2

	STDMETHODIMP MediaStream::SetStreamState(MF_STREAM_STATE state)
	{
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		if (state == m_state)
			return S_OK;
		if (state == MF_STREAM_STATE_PAUSED)
			return MF_E_INVALID_STATE_TRANSITION; // a live camera can't pause
		m_state = state;
		return S_OK;
	}

	STDMETHODIMP MediaStream::GetStreamState(MF_STREAM_STATE* state)
	{
		if (!state)
			return E_POINTER;
		std::lock_guard lock(m_lock);
		if (HRESULT const hr = checkShutdown(); FAILED(hr))
			return hr;
		*state = m_state;
		return S_OK;
	}
} // namespace present::vcam
