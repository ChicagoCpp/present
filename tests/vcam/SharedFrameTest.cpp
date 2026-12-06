#include "present/vcam/Nv12.h"
#include "present/vcam/SharedFrame.h"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <vector>

using namespace present::vcam;

namespace
{
	/// A SharedFrameHeader followed by its picture, as in the shared memory.
	struct FakeSharedMemory
	{
		FakeSharedMemory()
			: bytes(kSharedMemorySize)
		{
			initializeHeader(header());
		}
		SharedFrameHeader& header() { return *reinterpret_cast<SharedFrameHeader*>(bytes.data()); }
		std::byte* pixels() { return bytes.data() + kPixelsOffset; }

		std::vector<std::byte> bytes; // zeroed, like a new file mapping
	};

	std::vector<std::byte> picture(std::byte fill)
	{
		return std::vector<std::byte>(kPictureBytes, fill);
	}
} // namespace

TEST(SharedFrame, NewHeaderIsCompatibleAndEmpty)
{
	FakeSharedMemory memory;
	EXPECT_TRUE(isCompatible(memory.header()));
	EXPECT_EQ(memory.header().writerTickMs.load(), 0u);

	memory.header().width = 1280;
	EXPECT_FALSE(isCompatible(memory.header())) << "a camera with another size is rejected";
}

TEST(SharedFrame, ReaderGetsEachNewPictureOnce)
{
	FakeSharedMemory memory;
	std::vector<std::byte> out(kPictureBytes);
	std::uint32_t last = kNoSequence;

	writeFrame(memory.header(), memory.pixels(), picture(std::byte{7}).data(), 1000);
	EXPECT_EQ(memory.header().writerTickMs.load(), 1000u);
	EXPECT_EQ(readFrame(memory.header(), memory.pixels(), out.data(), last), ReadResult::Copied);
	EXPECT_EQ(out.front(), std::byte{7});
	EXPECT_EQ(out.back(), std::byte{7});
	EXPECT_EQ(readFrame(memory.header(), memory.pixels(), out.data(), last), ReadResult::Unchanged);

	writeFrame(memory.header(), memory.pixels(), picture(std::byte{9}).data(), 1033);
	EXPECT_EQ(readFrame(memory.header(), memory.pixels(), out.data(), last), ReadResult::Copied);
	EXPECT_EQ(out[kPictureBytes / 2], std::byte{9});
}

TEST(SharedFrame, ReaderBacksOffWhileWriterIsMidPicture)
{
	FakeSharedMemory memory;
	std::vector<std::byte> out(kPictureBytes);
	std::uint32_t last = kNoSequence;
	memory.header().sequence.fetch_add(1); // the writer has started a picture
	EXPECT_EQ(readFrame(memory.header(), memory.pixels(), out.data(), last), ReadResult::Busy);
	EXPECT_EQ(last, kNoSequence);
}

TEST(Nv12, ConvertsKnownColoursToLimitedRangeBt601)
{
	struct Case
	{
		std::uint8_t b, g, r;
		std::uint8_t y, u, v;
	};
	// Y = 16 + (66R + 129G + 25B) / 256, etc. (integer BT.601).
	constexpr std::array cases{
		Case{0, 0, 0, 16, 128, 128},	   // black
		Case{255, 255, 255, 235, 128, 128}, // white
		Case{0, 0, 255, 82, 90, 240},	   // red
		Case{255, 0, 0, 41, 240, 110},	   // blue
	};
	for (Case const& c : cases)
	{
		constexpr int w = 2;
		constexpr int h = 2;
		std::array<std::uint8_t, w * h * 4> bgrx{};
		for (int i = 0; i < w * h; ++i)
		{
			bgrx[i * 4 + 0] = c.b;
			bgrx[i * 4 + 1] = c.g;
			bgrx[i * 4 + 2] = c.r;
		}
		std::array<std::uint8_t, nv12Bytes(w, h)> nv12{};
		bgrxToNv12(bgrx.data(), w * 4, w, h, nv12.data());
		for (int i = 0; i < w * h; ++i)
		{
			EXPECT_EQ(nv12[i], c.y) << "B,G,R = " << int(c.b) << "," << int(c.g) << "," << int(c.r);
		}
		EXPECT_EQ(nv12[4], c.u);
		EXPECT_EQ(nv12[5], c.v);
	}
}

TEST(Nv12, AveragesChromaOverEach2x2Block)
{
	// Left block: two white and two black pixels → mid grey chroma (neutral).
	// Right block: all red. Row stride padded to check it's honoured.
	constexpr int w = 4;
	constexpr int h = 2;
	constexpr std::size_t stride = w * 4 + 8;
	std::array<std::uint8_t, stride * h> bgrx{};
	auto set = [&](int x, int y, std::uint8_t b, std::uint8_t g, std::uint8_t r)
	{
		std::uint8_t* p = &bgrx[std::size_t(y) * stride + std::size_t(x) * 4];
		p[0] = b;
		p[1] = g;
		p[2] = r;
	};
	set(0, 0, 255, 255, 255);
	set(1, 1, 255, 255, 255);
	for (int y = 0; y < 2; ++y)
	{
		set(2, y, 0, 0, 255);
		set(3, y, 0, 0, 255);
	}
	std::array<std::uint8_t, nv12Bytes(w, h)> nv12{};
	bgrxToNv12(bgrx.data(), stride, w, h, nv12.data());

	EXPECT_EQ(nv12[0], 235); // white
	EXPECT_EQ(nv12[1], 16);	 // black
	std::uint8_t const* uv = nv12.data() + w * h;
	EXPECT_EQ(uv[0], 128);
	EXPECT_EQ(uv[1], 128);
	EXPECT_EQ(uv[2], 90); // red
	EXPECT_EQ(uv[3], 240);
}
