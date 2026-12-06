#pragma once

#include "Common.h"

#include "present/vcam/SharedFrame.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace present::vcam
{
	/// Camera side of SharedFrame.h: creates the shared memory and turns its
	/// latest whole picture into samples. Shows black until the app writes, and
	/// again once the app has gone quiet for kWriterTimeoutMs.
	class FrameReader
	{
	public:
		FrameReader();
		~FrameReader();
		FrameReader(FrameReader const&) = delete;
		FrameReader& operator=(FrameReader const&) = delete;

		/// Bytes a picture of `subtype` (MFVideoFormat_NV12 or _RGB32) takes.
		static DWORD bytesFor(GUID const& subtype);

		/// Writes the current picture as `subtype` into `out` (bytesFor(subtype) bytes).
		void render(GUID const& subtype, BYTE* out);

	private:
		void refresh();
		bool attach();
		void detach();
		void showBlack();

		HANDLE m_mapping = nullptr;
		SharedFrameHeader* m_header = nullptr;
		std::byte const* m_pixels = nullptr;
		ULONGLONG m_nextAttachMs = 0;

		std::vector<std::byte> m_current; ///< the picture being shown (BGRX)
		std::vector<std::byte> m_scratch; ///< a read that may turn out torn
		std::uint32_t m_sequence = kNoSequence;
		bool m_black = false;
		std::uint64_t m_version = 0; ///< bumped whenever m_current changes

		std::vector<std::uint8_t> m_nv12;
		std::uint64_t m_nv12Version = ~std::uint64_t(0);
	};
} // namespace present::vcam
