#include "Activator.h"

#include "MediaSource.h"

namespace present::vcam
{
	Activator::Activator() = default;

	HRESULT Activator::initialize()
	{
		return MFCreateAttributes(&m_attributes, 1);
	}

	Activator::~Activator() = default;

	STDMETHODIMP Activator::QueryInterface(REFIID riid, void** object)
	{
		if (!object)
			return E_POINTER;
		if (riid == __uuidof(IUnknown) || riid == __uuidof(IMFAttributes) ||
			riid == __uuidof(IMFActivate))
		{
			*object = static_cast<IMFActivate*>(this);
			AddRef();
			return S_OK;
		}
		*object = nullptr;
		return E_NOINTERFACE;
	}

	STDMETHODIMP_(ULONG) Activator::AddRef()
	{
		return ++m_refs;
	}

	STDMETHODIMP_(ULONG) Activator::Release()
	{
		ULONG const refs = --m_refs;
		if (refs == 0)
			delete this;
		return refs;
	}

	STDMETHODIMP Activator::ActivateObject(REFIID riid, void** object)
	{
		if (!object)
			return E_POINTER;
		*object = nullptr;
		std::lock_guard lock(m_lock);
		if (!m_source)
		{
			if (HRESULT const hr = MediaSource::create(&m_source); FAILED(hr))
				return hr;
			log(L"media source created");
		}
		return m_source->QueryInterface(riid, object);
	}

	STDMETHODIMP Activator::ShutdownObject()
	{
		ComPtr<MediaSource> source;
		{
			std::lock_guard lock(m_lock);
			source.Swap(m_source);
		}
		if (source)
			source->Shutdown();
		return S_OK;
	}

	STDMETHODIMP Activator::DetachObject()
	{
		std::lock_guard lock(m_lock);
		m_source.Reset();
		return S_OK;
	}
} // namespace present::vcam
