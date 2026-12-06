#pragma once

// BGRX → NV12 conversion for the virtual camera. Most meeting apps ask a camera
// for NV12 (or a format Windows makes from it), so the camera offers NV12 as
// well as RGB32.

#include <cstddef>
#include <cstdint>

namespace present::vcam
{
	/// Bytes of an NV12 picture: a full-size Y plane, then interleaved U/V at half size.
	constexpr std::size_t nv12Bytes(int width, int height)
	{
		return std::size_t(width) * std::size_t(height) * 3 / 2;
	}

	/// Converts 32-bit B, G, R, X pixels to NV12 (BT.601, limited range: Y 16–235,
	/// U/V 16–240). `width` and `height` must be even. The output's planes are
	/// packed: Y with stride `width`, then UV with stride `width`.
	inline void bgrxToNv12(
		std::uint8_t const* bgrx, std::size_t stride, int width, int height, std::uint8_t* nv12)
	{
		std::uint8_t* yPlane = nv12;
		std::uint8_t* uvPlane = nv12 + std::size_t(width) * std::size_t(height);
		for (int row = 0; row < height; row += 2)
		{
			std::uint8_t const* top = bgrx + std::size_t(row) * stride;
			std::uint8_t const* bottom = top + stride;
			std::uint8_t* yTop = yPlane + std::size_t(row) * std::size_t(width);
			std::uint8_t* yBottom = yTop + width;
			std::uint8_t* uv = uvPlane + std::size_t(row / 2) * std::size_t(width);
			for (int col = 0; col < width; col += 2)
			{
				int sumR = 0;
				int sumG = 0;
				int sumB = 0;
				auto luma = [&](std::uint8_t const* px, std::uint8_t* y)
				{
					int const b = px[0];
					int const g = px[1];
					int const r = px[2];
					sumR += r;
					sumG += g;
					sumB += b;
					*y = std::uint8_t(((66 * r + 129 * g + 25 * b + 128) >> 8) + 16);
				};
				luma(top + col * 4, yTop + col);
				luma(top + col * 4 + 4, yTop + col + 1);
				luma(bottom + col * 4, yBottom + col);
				luma(bottom + col * 4 + 4, yBottom + col + 1);
				int const r = (sumR + 2) / 4;
				int const g = (sumG + 2) / 4;
				int const b = (sumB + 2) / 4;
				uv[col] = std::uint8_t(((-38 * r - 74 * g + 112 * b + 128) >> 8) + 128);
				uv[col + 1] = std::uint8_t(((112 * r - 94 * g - 18 * b + 128) >> 8) + 128);
			}
		}
	}
} // namespace present::vcam
