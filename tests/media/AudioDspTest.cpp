#include "present/media/AudioDsp.h"

#include <QtEndian>

#include <gtest/gtest.h>

#include <cmath>
#include <vector>

using namespace present::media;

namespace
{
	QAudioFormat format(int rate, int channels, QAudioFormat::SampleFormat sampleFormat)
	{
		QAudioFormat f;
		f.setSampleRate(rate);
		f.setChannelCount(channels);
		f.setSampleFormat(sampleFormat);
		return f;
	}

	/// A stereo ramp: frame i is (i, -i) / scale.
	std::vector<float> ramp(qsizetype frames, float scale = 1000.0f)
	{
		std::vector<float> samples;
		for (qsizetype i = 0; i < frames; ++i)
		{
			samples.push_back(float(i) / scale);
			samples.push_back(-float(i) / scale);
		}
		return samples;
	}
} // namespace

TEST(StereoConverter, PassesMixFormatThroughUnchangedAcrossChunks)
{
	std::vector<float> const input = ramp(300);
	StereoConverter converter;
	std::vector<float> out;
	QAudioFormat const mix = format(kMixSampleRate, 2, QAudioFormat::Float);
	converter.convert(mix, input.data(), 100, out);
	converter.convert(mix, input.data() + 200, 150, out);
	converter.convert(mix, input.data() + 500, 50, out);
	EXPECT_EQ(out, input);
}

TEST(StereoConverter, ConvertsMonoInt16ToStereoFloat)
{
	std::vector<qint16> const mono{0, 16384, -32768};
	StereoConverter converter;
	std::vector<float> out;
	converter.convert(format(kMixSampleRate, 1, QAudioFormat::Int16), mono.data(), 3, out);
	ASSERT_EQ(out.size(), 6u);
	EXPECT_FLOAT_EQ(out[0], 0.0f);
	EXPECT_FLOAT_EQ(out[2], 0.5f);
	EXPECT_FLOAT_EQ(out[3], 0.5f);
	EXPECT_FLOAT_EQ(out[4], -1.0f);
	EXPECT_FLOAT_EQ(out[5], -1.0f);
}

TEST(StereoConverter, UpsamplesByInterpolating)
{
	// 24 kHz -> 48 kHz: every other output frame is a midpoint.
	std::vector<float> const input{0.0f, 0.0f, 1.0f, -1.0f};
	StereoConverter converter;
	std::vector<float> out;
	converter.convertStereo(24000, input.data(), 2, out);
	std::vector<float> const expected{0.0f, 0.0f, 0.5f, -0.5f, 1.0f, -1.0f};
	EXPECT_EQ(out, expected);
}

TEST(StereoConverter, ChunkedResamplingMatchesOneShot)
{
	// Feeding a stream in pieces must give the same audio as feeding it whole:
	// anything else is an audible click at each chunk boundary.
	std::vector<float> const input = ramp(1000);
	StereoConverter whole(44100);
	std::vector<float> expected;
	whole.convertStereo(kMixSampleRate, input.data(), 1000, expected);

	StereoConverter pieces(44100);
	std::vector<float> out;
	for (qsizetype start = 0, size = 1; start < 1000; start += size, size = (size * 7) % 97 + 1)
	{
		qsizetype const n = std::min<qsizetype>(size, 1000 - start);
		pieces.convertStereo(kMixSampleRate, input.data() + start * 2, n, out);
	}
	ASSERT_EQ(out.size(), expected.size());
	for (size_t i = 0; i < out.size(); ++i)
	{
		EXPECT_NEAR(out[i], expected[i], 1e-5f) << "sample " << i;
	}
}

TEST(StereoConverter, KeepsLongRunRateExact)
{
	// One second at 44.1 kHz in 10 ms chunks becomes one second at 48 kHz.
	StereoConverter converter;
	std::vector<float> const chunk(441 * 2, 0.25f);
	std::vector<float> out;
	for (int i = 0; i < 100; ++i)
	{
		converter.convertStereo(44100, chunk.data(), 441, out);
	}
	EXPECT_NEAR(double(out.size() / 2), 48000.0, 2.0);
}

TEST(StereoConverter, FoldsSurroundCentreIntoBothSides)
{
	QAudioFormat surround = format(kMixSampleRate, 6, QAudioFormat::Float);
	surround.setChannelConfig(QAudioFormat::ChannelConfigSurround5Dot1);
	int const center = surround.channelOffset(QAudioFormat::FrontCenter);
	ASSERT_GE(center, 2);
	std::vector<float> frame(6, 0.0f);
	frame[size_t(center)] = 1.0f; // dialogue only
	StereoConverter converter;
	std::vector<float> out;
	converter.convert(surround, frame.data(), 1, out);
	ASSERT_EQ(out.size(), 2u);
	EXPECT_GT(out[0], 0.5f);
	EXPECT_FLOAT_EQ(out[0], out[1]);
}

TEST(FrameFifo, MixesWithGainAndReportsHowMuchItHad)
{
	FrameFifo fifo(100);
	std::vector<float> const input{0.5f, -0.5f, 0.25f, -0.25f};
	fifo.push(input);
	std::vector<float> mix(6, 0.1f); // room for three frames
	EXPECT_EQ(fifo.mixInto(mix.data(), 3, 2.0f), 2);
	std::vector<float> const expected{1.1f, -0.9f, 0.6f, -0.4f, 0.1f, 0.1f};
	for (size_t i = 0; i < mix.size(); ++i)
	{
		EXPECT_FLOAT_EQ(mix[i], expected[i]);
	}
	EXPECT_EQ(fifo.frames(), 0);
}

TEST(FrameFifo, DropsOldestBeyondCapacity)
{
	FrameFifo fifo(3);
	std::vector<float> const input = ramp(5, 1.0f); // frames 0..4
	fifo.push(input);
	EXPECT_EQ(fifo.frames(), 3);
	std::vector<float> mix(2, 0.0f);
	fifo.mixInto(mix.data(), 1, 1.0f);
	EXPECT_FLOAT_EQ(mix[0], 2.0f); // frames 0 and 1 were dropped
}

TEST(FrameFifo, KeepsOrderAcrossManyPushesAndPops)
{
	FrameFifo fifo(10'000);
	float next = 0.0f;
	float expected = 0.0f;
	for (int round = 0; round < 50; ++round)
	{
		std::vector<float> chunk;
		for (int i = 0; i < 37; ++i, next += 1.0f)
		{
			chunk.push_back(next);
			chunk.push_back(next);
		}
		fifo.push(chunk);
		std::vector<float> mix(2 * 29, 0.0f);
		qsizetype const n = fifo.mixInto(mix.data(), 29, 1.0f);
		for (qsizetype i = 0; i < n; ++i, expected += 1.0f)
		{
			ASSERT_FLOAT_EQ(mix[size_t(i) * 2], expected);
		}
	}
}

TEST(FromStereo, WritesInt16WithClamping)
{
	std::vector<float> const stereo{0.5f, -0.5f, 2.0f, -2.0f};
	QByteArray out;
	fromStereo(stereo.data(), 2, format(kMixSampleRate, 2, QAudioFormat::Int16), out);
	ASSERT_EQ(out.size(), 8);
	auto const* p = reinterpret_cast<uchar const*>(out.constData());
	EXPECT_EQ(qFromUnaligned<qint16>(p), 16384);
	EXPECT_EQ(qFromUnaligned<qint16>(p + 2), -16384);
	EXPECT_EQ(qFromUnaligned<qint16>(p + 4), 32767);
	EXPECT_EQ(qFromUnaligned<qint16>(p + 6), -32767);
}

TEST(FromStereo, AveragesToMonoAndSilencesExtraChannels)
{
	std::vector<float> const stereo{0.5f, 0.25f};
	QByteArray mono;
	fromStereo(stereo.data(), 1, format(kMixSampleRate, 1, QAudioFormat::Float), mono);
	EXPECT_FLOAT_EQ(qFromUnaligned<float>(mono.constData()), 0.375f);

	QByteArray quad;
	fromStereo(stereo.data(), 1, format(kMixSampleRate, 4, QAudioFormat::UInt8), quad);
	ASSERT_EQ(quad.size(), 4);
	EXPECT_EQ(uchar(quad[2]), 128); // silence in unsigned 8-bit
	EXPECT_EQ(uchar(quad[3]), 128);
}

TEST(PeakLevel, IsLargestMagnitude)
{
	std::vector<float> const samples{0.1f, -0.7f, 0.3f};
	EXPECT_FLOAT_EQ(peakLevel(samples.data(), 3), 0.7f);
	EXPECT_FLOAT_EQ(peakLevel(nullptr, 0), 0.0f);
}

TEST(Voices, OverlappingSoundsAreSummedNotQueued)
{
	using present::media::Clip;
	using present::media::Voices;
	// Two stereo frames of 0.5, and three of 0.25.
	Clip const a = std::make_shared<std::vector<float> const>(std::vector<float>(4, 0.5f));
	Clip const b = std::make_shared<std::vector<float> const>(std::vector<float>(6, 0.25f));
	Voices voices;
	voices.add(a, 1.0f);
	voices.add(b, 2.0f); // its own gain
	EXPECT_EQ(voices.count(), 2);

	std::vector<float> mix(2, 0.0f);
	voices.mixInto(mix.data(), 1, 1.0f);
	EXPECT_FLOAT_EQ(mix[0], 0.5f + 0.5f) << "both at once";

	std::vector<float> rest(6, 0.0f);
	voices.mixInto(rest.data(), 3, 0.5f); // and the mixer's gain
	EXPECT_FLOAT_EQ(rest[0], 0.5f * (0.5f + 0.5f));
	EXPECT_FLOAT_EQ(rest[2], 0.5f * 0.5f) << "the shorter one has ended";
	EXPECT_FLOAT_EQ(rest[4], 0.0f);
	EXPECT_EQ(voices.count(), 0) << "both done, forgotten";

	voices.add(nullptr, 1.0f);
	voices.add(std::make_shared<std::vector<float> const>(), 1.0f);
	EXPECT_EQ(voices.count(), 0) << "nothing to play";
}