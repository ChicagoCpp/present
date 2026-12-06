// Windows virtual camera: registers present's camera with Frame Server
// (MFCreateVirtualCamera, Windows 11) and writes pictures to the shared memory
// that the camera's media source (src/vcam) reads.

#include "VirtualCameraBackend.h"

#include "present/vcam/SharedFrame.h"

#include <QCoreApplication>
#include <QImage>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <mfapi.h>
#include <mfvirtualcamera.h>
#include <wrl/client.h>

#include <string>

namespace present::media
{
	namespace
	{
		using Microsoft::WRL::ComPtr;
		using namespace present::vcam;

		// Looked up at run time: these exist only on Windows 11, and linking them
		// would stop present starting on Windows 10.
		using IsSupportedFn = HRESULT(WINAPI*)(MFVirtualCameraType, BOOL*);
		using CreateFn = HRESULT(WINAPI*)(
			MFVirtualCameraType, MFVirtualCameraLifetime, MFVirtualCameraAccess, LPCWSTR,
			LPCWSTR, GUID const*, ULONG, IMFVirtualCamera**);

		QString tr(char const* text)
		{
			return QCoreApplication::translate("VirtualCamera", text);
		}

		QString describe(HRESULT hr)
		{
			wchar_t* text = nullptr;
			FormatMessageW(
				FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
					FORMAT_MESSAGE_IGNORE_INSERTS,
				nullptr, DWORD(hr), 0, reinterpret_cast<LPWSTR>(&text), 0, nullptr);
			QString message = text ? QString::fromWCharArray(text).trimmed() : QString();
			LocalFree(text);
			QString const code = QStringLiteral("0x%1").arg(quint32(hr), 8, 16, QLatin1Char('0'));
			return message.isEmpty() ? code : QStringLiteral("%1 (%2)").arg(message, code);
		}

		bool isRegistered()
		{
			std::wstring const key = std::wstring(L"CLSID\\") + kSourceClsid + L"\\InprocServer32";
			HKEY handle = nullptr;
			if (RegOpenKeyExW(HKEY_CLASSES_ROOT, key.c_str(), 0, KEY_READ, &handle) != ERROR_SUCCESS)
			{
				return false;
			}
			RegCloseKey(handle);
			return true;
		}

		class WindowsBackend final : public VirtualCameraBackend
		{
		public:
			~WindowsBackend() override
			{
				stop();
				if (m_library)
				{
					FreeLibrary(m_library);
				}
			}

			QString start() override
			{
				stop();
				if (!m_library)
				{
					m_library = LoadLibraryW(L"mfsensorgroup.dll");
				}
				auto const isSupported = m_library ? reinterpret_cast<IsSupportedFn>(reinterpret_cast<void*>(
														 GetProcAddress(m_library, "MFIsVirtualCameraTypeSupported")))
												   : nullptr;
				auto const create = m_library ? reinterpret_cast<CreateFn>(reinterpret_cast<void*>(
													GetProcAddress(m_library, "MFCreateVirtualCamera")))
											  : nullptr;
				BOOL supported = FALSE;
				if (!isSupported || !create ||
					FAILED(isSupported(MFVirtualCameraType_SoftwareCameraSource, &supported)) ||
					!supported)
				{
					return tr("This version of Windows can't host virtual cameras (Windows 11 "
							  "is needed).");
				}
				if (!isRegistered())
				{
					return tr("present's camera isn't installed. Run scripts\\register_vcam.ps1 "
							  "as administrator, then try again.");
				}
				HRESULT hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
				if (FAILED(hr))
				{
					return tr("Can't start Media Foundation: %1").arg(describe(hr));
				}
				m_mfStarted = true;

				// Session lifetime: the camera goes away when we stop or present exits.
				hr = create(
					MFVirtualCameraType_SoftwareCameraSource, MFVirtualCameraLifetime_Session,
					MFVirtualCameraAccess_CurrentUser, kFriendlyName, kSourceClsid, nullptr, 0,
					&m_camera);
				if (SUCCEEDED(hr))
				{
					hr = m_camera->Start(nullptr);
				}
				if (FAILED(hr))
				{
					stop();
					return tr("Can't create the camera: %1").arg(describe(hr));
				}
				return {};
			}

			void stop() override
			{
				detach();
				if (m_camera)
				{
					m_camera->Shutdown();
					m_camera.Reset();
				}
				if (m_mfStarted)
				{
					MFShutdown();
					m_mfStarted = false;
				}
			}

			bool keepAlive() override
			{
				if (!m_header && !attach())
				{
					return false;
				}
				m_header->writerTickMs.store(GetTickCount64(), std::memory_order_release);
				return true;
			}

			void write(QImage const& picture) override
			{
				if (!m_header || picture.width() != kWidth || picture.height() != kHeight ||
					picture.format() != QImage::Format_RGB32 ||
					std::size_t(picture.bytesPerLine()) != kStride)
				{
					return;
				}
				writeFrame(
					*m_header, m_pixels, reinterpret_cast<std::byte const*>(picture.constBits()),
					GetTickCount64());
			}

		private:
			/// Opens the shared memory, which the camera creates once an app uses it.
			bool attach()
			{
				m_mapping = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, kSharedMemoryName);
				if (!m_mapping)
				{
					return false;
				}
				void* view =
					MapViewOfFile(m_mapping, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, kSharedMemorySize);
				auto* header = static_cast<SharedFrameHeader*>(view);
				if (!header || !isCompatible(*header))
				{
					if (view)
					{
						UnmapViewOfFile(view);
					}
					CloseHandle(m_mapping);
					m_mapping = nullptr;
					return false;
				}
				m_header = header;
				m_pixels = static_cast<std::byte*>(view) + kPixelsOffset;
				return true;
			}

			void detach()
			{
				if (m_header)
				{
					// Tell the camera at once that we've gone, so it shows black.
					m_header->writerTickMs.store(0, std::memory_order_release);
					UnmapViewOfFile(m_header);
					m_header = nullptr;
					m_pixels = nullptr;
				}
				if (m_mapping)
				{
					CloseHandle(m_mapping);
					m_mapping = nullptr;
				}
			}

			HMODULE m_library = nullptr;
			bool m_mfStarted = false;
			ComPtr<IMFVirtualCamera> m_camera;
			HANDLE m_mapping = nullptr;
			SharedFrameHeader* m_header = nullptr;
			std::byte* m_pixels = nullptr;
		};
	} // namespace

	std::unique_ptr<VirtualCameraBackend> VirtualCameraBackend::create()
	{
		return std::make_unique<WindowsBackend>();
	}
} // namespace present::media
