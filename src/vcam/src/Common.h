#pragma once

// Shared includes and helpers for the virtual camera DLL. Windows only; no Qt:
// this DLL is loaded by the Frame Server service, not by present.

#include <windows.h>

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <wrl/client.h>
// Last: ks.h redefines GUID_NULL as a macro that breaks cguid.h if it follows.
#include <ks.h>

#include <atomic>

#ifndef _IKsControl_
#define _IKsControl_
/// Declared here because ksproxy.h, its home, needs the DirectShow headers.
/// Methods in vtable order, as ksproxy.h declares them.
struct __declspec(uuid("28F54685-06FD-11D2-B27A-00A0C9223196")) IKsControl : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE KsProperty(
		PKSPROPERTY property, ULONG propertyLength, LPVOID data, ULONG dataLength,
		ULONG* bytesReturned) = 0;
	virtual HRESULT STDMETHODCALLTYPE KsMethod(
		PKSMETHOD method, ULONG methodLength, LPVOID data, ULONG dataLength,
		ULONG* bytesReturned) = 0;
	virtual HRESULT STDMETHODCALLTYPE KsEvent(
		PKSEVENT event, ULONG eventLength, LPVOID data, ULONG dataLength,
		ULONG* bytesReturned) = 0;
};
#endif

namespace present::vcam
{
	using Microsoft::WRL::ComPtr;

	/// COM objects alive in this DLL; it may unload only when there are none.
	std::atomic<long>& liveObjects();

	/// Writes a line to the debugger output (view it with Sysinternals DebugView;
	/// tick "Capture Global Win32", since Frame Server runs in session 0).
	void log(wchar_t const* format, ...);

	/// Counts the object it is a member of in liveObjects().
	struct LiveObject
	{
		LiveObject() { ++liveObjects(); }
		~LiveObject() { --liveObjects(); }
		LiveObject(LiveObject const&) = delete;
		LiveObject& operator=(LiveObject const&) = delete;
	};

	/// GUID of the KS pin category for video capture (PINNAME_VIDEO_CAPTURE in
	/// ksmedia.h, which needs DirectShow headers to include).
	inline constexpr GUID kPinCategoryVideoCapture = {
		0xFB6C4281, 0x0353, 0x11D1, {0x90, 0x5F, 0x00, 0x00, 0xC0, 0xCC, 0x16, 0xBA}};
} // namespace present::vcam
