// DLL entry points: COM class factory and self-registration (regsvr32).

#include "Activator.h"
#include "Common.h"

#include "present/vcam/SharedFrame.h"

#include <cstdarg>
#include <cstdio>
#include <new>
#include <string>

namespace present::vcam
{
	std::atomic<long>& liveObjects()
	{
		static std::atomic<long> count{0};
		return count;
	}

	void log(wchar_t const* format, ...)
	{
		wchar_t line[512] = L"present-vcam: ";
		size_t const prefix = wcslen(line);
		va_list args;
		va_start(args, format);
		_vsnwprintf_s(line + prefix, std::size(line) - prefix, _TRUNCATE, format, args);
		va_end(args);
		wcscat_s(line, L"\n");
		OutputDebugStringW(line);
	}
} // namespace present::vcam

namespace
{
	using namespace present::vcam;

	HMODULE g_module = nullptr;
	std::atomic<long> g_serverLocks{0};

	CLSID sourceClsid()
	{
		CLSID clsid{};
		CLSIDFromString(kSourceClsid, &clsid);
		return clsid;
	}

	std::wstring clsidKey()
	{
		return std::wstring(L"SOFTWARE\\Classes\\CLSID\\") + kSourceClsid;
	}

	class ClassFactory final : public IClassFactory, LiveObject
	{
	public:
		STDMETHODIMP QueryInterface(REFIID riid, void** object) override
		{
			if (!object)
				return E_POINTER;
			if (riid == __uuidof(IUnknown) || riid == __uuidof(IClassFactory))
			{
				*object = static_cast<IClassFactory*>(this);
				AddRef();
				return S_OK;
			}
			*object = nullptr;
			return E_NOINTERFACE;
		}
		STDMETHODIMP_(ULONG) AddRef() override { return ++m_refs; }
		STDMETHODIMP_(ULONG) Release() override
		{
			ULONG const refs = --m_refs;
			if (refs == 0)
				delete this;
			return refs;
		}

		STDMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** object) override
		{
			if (!object)
				return E_POINTER;
			*object = nullptr;
			if (outer)
				return CLASS_E_NOAGGREGATION;
			ComPtr<Activator> activator;
			activator.Attach(new (std::nothrow) Activator());
			if (!activator)
				return E_OUTOFMEMORY;
			if (HRESULT const hr = activator->initialize(); FAILED(hr))
				return hr;
			return activator->QueryInterface(riid, object);
		}

		STDMETHODIMP LockServer(BOOL lock) override
		{
			lock ? ++g_serverLocks : --g_serverLocks;
			return S_OK;
		}

	private:
		~ClassFactory() = default;
		std::atomic<ULONG> m_refs{1};
	};

	LSTATUS setString(std::wstring const& key, wchar_t const* name, wchar_t const* value)
	{
		return RegSetKeyValueW(
			HKEY_LOCAL_MACHINE, key.c_str(), name, REG_SZ, value,
			DWORD((wcslen(value) + 1) * sizeof(wchar_t)));
	}
} // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		g_module = module;
		DisableThreadLibraryCalls(module);
	}
	return TRUE;
}

STDAPI DllCanUnloadNow()
{
	return liveObjects() == 0 && g_serverLocks == 0 ? S_OK : S_FALSE;
}

STDAPI DllGetClassObject(REFCLSID clsid, REFIID riid, LPVOID* object)
{
	if (!object)
		return E_POINTER;
	*object = nullptr;
	if (clsid != sourceClsid())
		return CLASS_E_CLASSNOTAVAILABLE;
	ComPtr<ClassFactory> factory;
	factory.Attach(new (std::nothrow) ClassFactory());
	if (!factory)
		return E_OUTOFMEMORY;
	return factory->QueryInterface(riid, object);
}

STDAPI DllRegisterServer()
{
	wchar_t path[MAX_PATH];
	DWORD const length = GetModuleFileNameW(g_module, path, DWORD(std::size(path)));
	if (length == 0 || length == std::size(path))
		return HRESULT_FROM_WIN32(GetLastError());

	std::wstring const key = clsidKey();
	std::wstring const server = key + L"\\InprocServer32";
	LSTATUS status = setString(key, nullptr, L"present virtual camera");
	if (status == ERROR_SUCCESS)
		status = setString(server, nullptr, path);
	if (status == ERROR_SUCCESS)
		status = setString(server, L"ThreadingModel", L"Both");
	return HRESULT_FROM_WIN32(status);
}

STDAPI DllUnregisterServer()
{
	LSTATUS const status = RegDeleteTreeW(HKEY_LOCAL_MACHINE, clsidKey().c_str());
	return status == ERROR_FILE_NOT_FOUND ? S_OK : HRESULT_FROM_WIN32(status);
}
