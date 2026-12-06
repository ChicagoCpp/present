#pragma once

// The contract between the present app, which writes the camera's picture, and
// the virtual camera's media source DLL, which Windows' Frame Server service
// loads and which reads it. Both sides include this file. It stays plain C++
// (no Qt, no Windows headers) so the DLL needn't load Qt and so the protocol is
// unit-testable on every OS.

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace present::vcam
{
	inline constexpr int kWidth = 1920;
	inline constexpr int kHeight = 1080;
	inline constexpr int kFramesPerSecond = 30;
	/// Bytes per row of the shared picture: 32-bit B, G, R, X, top row first
	/// (MFVideoFormat_RGB32 with a positive stride; QImage::Format_RGB32).
	inline constexpr std::size_t kStride = std::size_t(kWidth) * 4;
	inline constexpr std::size_t kPictureBytes = kStride * kHeight;

	/// COM class of the media source, as registered by scripts/register_vcam.ps1.
	inline constexpr wchar_t kSourceClsid[] = L"{E4E3057B-C280-4D85-B5EF-F0A5A32FE19A}";
	/// The camera's name in meeting apps.
	inline constexpr wchar_t kFriendlyName[] = L"present";

	/// Shared memory: a SharedFrameHeader, then the picture at kPixelsOffset.
	///
	/// The camera DLL creates it. It runs inside a service, which may create
	/// names in the Global namespace (an ordinary app may not), and it grants
	/// interactive users access. The app opens it once a meeting app has started
	/// using the camera.
	inline constexpr wchar_t kSharedMemoryName[] = L"Global\\present-virtual-camera";
	inline constexpr std::size_t kPixelsOffset = 4096;
	inline constexpr std::size_t kSharedMemorySize = kPixelsOffset + kPictureBytes;

	inline constexpr std::uint32_t kMagic = 0x31435650; // "PVC1"

	/// The camera shows black once the app has been silent this long.
	inline constexpr std::uint64_t kWriterTimeoutMs = 3000;

	struct SharedFrameHeader
	{
		/// Written last by the creator, once the fields below are set.
		std::atomic<std::uint32_t> magic;
		std::uint32_t width;
		std::uint32_t height;
		std::uint32_t stride;
		/// Seqlock: odd while the app is writing the picture, even when it's whole.
		std::atomic<std::uint32_t> sequence;
		/// GetTickCount64() when the app last wrote the picture or said it's alive.
		std::atomic<std::uint64_t> writerTickMs;
	};
	static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
	static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
	static_assert(sizeof(SharedFrameHeader) <= kPixelsOffset);

	/// Sets up a newly created header (camera side).
	inline void initializeHeader(SharedFrameHeader& header)
	{
		header.width = kWidth;
		header.height = kHeight;
		header.stride = std::uint32_t(kStride);
		header.sequence.store(0, std::memory_order_relaxed);
		header.writerTickMs.store(0, std::memory_order_relaxed);
		header.magic.store(kMagic, std::memory_order_release);
	}

	/// Whether `header` was set up by a camera that speaks this protocol (app side).
	inline bool isCompatible(SharedFrameHeader const& header)
	{
		return header.magic.load(std::memory_order_acquire) == kMagic && header.width == kWidth &&
			   header.height == kHeight && header.stride == kStride;
	}

	/// Copies a whole picture (kPictureBytes) in. App side.
	inline void writeFrame(
		SharedFrameHeader& header, std::byte* pixels, std::byte const* picture, std::uint64_t nowMs)
	{
		header.sequence.fetch_add(1, std::memory_order_relaxed); // odd: being written
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy(pixels, picture, kPictureBytes);
		header.sequence.fetch_add(1, std::memory_order_release); // even: whole again
		header.writerTickMs.store(nowMs, std::memory_order_release);
	}

	enum class ReadResult
	{
		Unchanged, ///< nothing new since `lastSequence`
		Copied,	   ///< `destination` holds a whole, newer picture
		Busy,	   ///< the app was writing; `destination` may be torn, so discard it
	};

	/// A `lastSequence` that matches no picture, so the first read copies.
	inline constexpr std::uint32_t kNoSequence = 0xFFFF'FFFF;

	/// Copies the picture out (kPictureBytes) if it is whole and newer than
	/// `lastSequence`, and then updates `lastSequence`. Camera side.
	inline ReadResult readFrame(
		SharedFrameHeader const& header, std::byte const* pixels, std::byte* destination,
		std::uint32_t& lastSequence)
	{
		std::uint32_t const before = header.sequence.load(std::memory_order_acquire);
		if (before & 1u)
		{
			return ReadResult::Busy;
		}
		if (before == lastSequence)
		{
			return ReadResult::Unchanged;
		}
		std::memcpy(destination, pixels, kPictureBytes);
		std::atomic_thread_fence(std::memory_order_acquire);
		if (header.sequence.load(std::memory_order_relaxed) != before)
		{
			return ReadResult::Busy;
		}
		lastSequence = before;
		return ReadResult::Copied;
	}
} // namespace present::vcam
