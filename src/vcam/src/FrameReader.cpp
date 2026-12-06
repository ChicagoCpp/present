#include "FrameReader.h"

#include "present/vcam/Nv12.h"

#include <sddl.h>

#include <algorithm>
#include <cstring>

namespace present::vcam
{
	namespace
	{
		/// Full control for the service and administrators; read/write for
		/// interactive users, so present (an ordinary app) can write pictures.
		constexpr wchar_t kSharedMemorySddl[] =
			L"D:(A;;GA;;;SY)(A;;GA;;;LS)(A;;GA;;;BA)(A;;GRGW;;;IU)";
		constexpr ULONGLONG kAttachRetryMs = 1000;
	} // namespace

	FrameReader::FrameReader()
		: m_current(kPictureBytes)
		, m_scratch(kPictureBytes)
		, m_nv12(nv12Bytes(kWidth, kHeight))
	{
		showBlack();
	}

	FrameReader::~FrameReader()
	{
		detach();
	}

	DWORD FrameReader::bytesFor(GUID const& subtype)
	{
		return subtype == MFVideoFormat_NV12 ? DWORD(nv12Bytes(kWidth, kHeight))
											 : DWORD(kPictureBytes);
	}

	void FrameReader::render(GUID const& subtype, BYTE* out)
	{
		refresh();
		if (subtype == MFVideoFormat_NV12)
		{
			if (m_nv12Version != m_version)
			{
				bgrxToNv12(
					reinterpret_cast<std::uint8_t const*>(m_current.data()), kStride, kWidth, kHeight,
					m_nv12.data());
				m_nv12Version = m_version;
			}
			std::memcpy(out, m_nv12.data(), m_nv12.size());
		}
		else
		{
			std::memcpy(out, m_current.data(), m_current.size());
		}
	}

	void FrameReader::refresh()
	{
		if (!attach())
		{
			showBlack();
			return;
		}
		ULONGLONG const now = GetTickCount64();
		std::uint64_t const written = m_header->writerTickMs.load(std::memory_order_acquire);
		if (written == 0 || now - written > kWriterTimeoutMs)
		{
			showBlack();
			return;
		}
		if (readFrame(*m_header, m_pixels, m_scratch.data(), m_sequence) == ReadResult::Copied)
		{
			m_current.swap(m_scratch);
			m_black = false;
			++m_version;
		}
	}

	bool FrameReader::attach()
	{
		if (m_header)
		{
			return true;
		}
		ULONGLONG const now = GetTickCount64();
		if (now < m_nextAttachMs)
		{
			return false;
		}
		m_nextAttachMs = now + kAttachRetryMs;

		PSECURITY_DESCRIPTOR descriptor = nullptr;
		SECURITY_ATTRIBUTES security{sizeof(security), nullptr, FALSE};
		if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
				kSharedMemorySddl, SDDL_REVISION_1, &descriptor, nullptr))
		{
			security.lpSecurityDescriptor = descriptor;
		}
		m_mapping = CreateFileMappingW(
			INVALID_HANDLE_VALUE, &security, PAGE_READWRITE, 0, DWORD(kSharedMemorySize),
			kSharedMemoryName);
		bool const created = m_mapping && GetLastError() != ERROR_ALREADY_EXISTS;
		LocalFree(descriptor);
		if (!m_mapping)
		{
			log(L"CreateFileMapping(%s) failed: %lu", kSharedMemoryName, GetLastError());
			m_mapping = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, kSharedMemoryName);
		}
		if (!m_mapping)
		{
			return false;
		}
		void* view =
			MapViewOfFile(m_mapping, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, kSharedMemorySize);
		if (!view)
		{
			log(L"MapViewOfFile failed: %lu", GetLastError());
			detach();
			return false;
		}
		m_header = static_cast<SharedFrameHeader*>(view);
		m_pixels = static_cast<std::byte const*>(view) + kPixelsOffset;
		if (created || m_header->magic.load(std::memory_order_acquire) != kMagic)
		{
			initializeHeader(*m_header);
		}
		m_sequence = kNoSequence;
		log(L"attached to shared memory (%s)", created ? L"created" : L"opened");
		return true;
	}

	void FrameReader::detach()
	{
		if (m_header)
		{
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

	void FrameReader::showBlack()
	{
		// When the app comes back, show its picture even if it hasn't changed.
		m_sequence = kNoSequence;
		if (!m_black)
		{
			std::fill(m_current.begin(), m_current.end(), std::byte{0});
			m_black = true;
			++m_version;
		}
	}
} // namespace present::vcam
