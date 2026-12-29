// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 Patrick Demichiel
#pragma once
// Streaming stereo sample rate converter: windowed-sinc interpolation from a fixed table of
// fractional phases. Push input at one rate, pull output at another.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#if defined(__SSE2__) || defined(_M_X64)
 #include <emmintrin.h>
 #define ECHODOCK_SSE2 1
#endif

class StreamResampler
{
	static constexpr double Pi = 3.14159265358979323846;	// M_PI is not standard (MSVC lacks it)

public:
	static constexpr int Taps = 16;			// zero crossings per side * 2
	static constexpr int Phases = 256;
	// an output comes this many input samples after the input it shows: half the kernel, and one more from where
	// reset() starts reading
	static constexpr int Delay = Taps / 2 + 1;

	// _maxPush: the most frames that come between two pulls. Only for more than that does push() allocate
	void setRates(double _inRate, double _outRate, size_t _maxPush = 256)
	{
		m_step = _inRate / _outRate;
		// cutoff below the lower Nyquist, a little margin for the transition band
		const double cutoff = 0.92 * std::min(1.0, 1.0 / m_step);
		for (int p = 0; p <= Phases; ++p)
		{
			const double frac = static_cast<double>(p) / Phases;
			double sum = 0;
			for (int t = 0; t < Taps; ++t)
			{
				const double x = (t - (Taps / 2 - 1)) - frac;	// distance to the output point
				const double sinc = x == 0.0 ? 1.0 : std::sin(Pi * x * cutoff) / (Pi * x * cutoff);
				const double w = 0.42 + 0.5 * std::cos(Pi * x / (Taps / 2)) + 0.08 * std::cos(2 * Pi * x / (Taps / 2));
				const double v = std::abs(x) >= Taps / 2 ? 0.0 : sinc * w * cutoff;
				m_table[p][t] = static_cast<float>(v);
				sum += v;
			}
			for (int t = 0; t < Taps; ++t)
				m_table[p][t] = static_cast<float>(m_table[p][t] / sum);
		}
		m_x.resize(2 * (_maxPush + 4 * Taps));
		reset();
	}

	void reset()
	{
		std::fill_n(m_x.begin(), 2 * Taps, 0.0f);
		m_first = 0;
		m_end = Taps;
		m_pos = Taps / 2 - 1;
	}

	// _stride: from one sample of a side to its next, 2 for interleaved frames
	void push(const float* _l, const float* _r, size_t _n, size_t _stride = 1)
	{
		if (2 * (m_end - m_first + _n) > m_x.size())
		{
			dropUsed();
			if (2 * (m_end - m_first + _n) > m_x.size())
				m_x.resize(2 * (m_end - m_first + _n));
		}
		float* x = m_x.data() + 2 * (m_end - m_first);
		for (size_t i = 0; i < _n; ++i)
		{
			x[2 * i] = _l[i * _stride];
			x[2 * i + 1] = _r[i * _stride];
		}
		m_end += _n;
	}

	// outputs that can be produced right now
	size_t available() const
	{
		const double last = static_cast<double>(m_end) - Taps / 2 - 1;
		if (last < m_pos) return 0;
		return static_cast<size_t>((last - m_pos) / m_step) + 1;
	}

	void pull(float* _l, float* _r, size_t _n, size_t _stride = 1)
	{
		for (size_t i = 0; i < _n; ++i)
		{
			const auto ip = static_cast<int>(m_pos);
			const double frac = m_pos - ip;
			const auto ph = static_cast<int>(frac * Phases + 0.5);
			const size_t base = static_cast<size_t>(ip) - (Taps / 2 - 1) - m_first;
			const auto s = apply(m_table[ph].data(), m_x.data() + 2 * base);
			_l[i * _stride] = s[0];
			_r[i * _stride] = s[1];
			m_pos += m_step;
		}
		// now and then the count starts again from what is still needed, for the precision of m_pos
		if (firstNeeded() > 4096)
		{
			dropUsed();
			m_pos -= static_cast<double>(m_first);
			m_end -= m_first;
			m_first = 0;
		}
	}

private:
	// both sides' sums at once, each added up in the order of the taps
	static std::array<float, 2> apply(const float* _k, const float* _x)
	{
		std::array<float, 2> s{};
#ifdef ECHODOCK_SSE2
		// GCC does not pair the two sides by itself: it adds up one after the other, a sample at a time
		__m128 sum = _mm_setzero_ps();
		const auto add = [&sum](const __m128 _two) { sum = _mm_add_ps(_mm_add_ps(sum, _two), _mm_movehl_ps(_two, _two)); };
		for (int t = 0; t < Taps; t += 4)
		{
			const __m128 k = _mm_loadu_ps(_k + t);
			add(_mm_mul_ps(_mm_unpacklo_ps(k, k), _mm_loadu_ps(_x + 2 * t)));
			add(_mm_mul_ps(_mm_unpackhi_ps(k, k), _mm_loadu_ps(_x + 2 * t + 4)));
		}
		_mm_storel_pi(reinterpret_cast<__m64*>(s.data()), sum);
#else
		for (int t = 0; t < Taps; ++t)
			for (int side = 0; side < 2; ++side)
				s[side] += _k[t] * _x[2 * t + side];
#endif
		return s;
	}

	size_t firstNeeded() const { return static_cast<size_t>(m_pos) - (Taps / 2 - 1); }

	// moves the few frames that future outputs need to the front of m_x
	void dropUsed()
	{
		const size_t from = std::min(firstNeeded(), m_end);
		if (from > m_first)		// std::copy may not copy a range onto itself
			std::copy(m_x.begin() + static_cast<std::ptrdiff_t>(2 * (from - m_first)),
				m_x.begin() + static_cast<std::ptrdiff_t>(2 * (m_end - m_first)), m_x.begin());
		m_first = from;
	}

	double m_step = 1.0;
	double m_pos = 0;				// the next output's place, in input frames
	size_t m_first = 0, m_end = 0;	// the input frames in m_x: from, to
	std::vector<float> m_x = std::vector<float>(2 * Taps);	// interleaved
	std::array<std::array<float, Taps>, Phases + 1> m_table{};
};
