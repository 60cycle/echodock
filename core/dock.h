// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 Patrick Demichiel
#pragma once
// The dock: a DSP56364 (on the dsp56300 emulator) running the program from the module's flash, its codec at
// 39 060 Hz and the delay line's SRAM. The module talks to it over SHI; here its parameter writes go straight
// into X memory between two samples, which is what the program's SHI handler does with them (see NOTES.md).

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "flash.h"

namespace dsp56k
{
	class DSP;
	class Memory;
	class Peripherals56362;
	class PeripheralsNop;
	class DefaultMemoryValidator;
}

namespace ep
{
	class Dock
	{
	public:
		// 3.6864 MHz × 434 / 16 = 99.99 MHz core, ESAI frame = core / 2560
		static constexpr double SampleRate = 39060.0;

		// Port C inputs the program reads (NOTES.md). Pin 9: stereo processing for the functions that allow it
		static constexpr uint32_t PinStereo = 1u << 9;

		// boots the program, runs each of its blocks once (so that the JIT has compiled them) and then a moment on
		// silence. ready() is false if it never came up
		explicit Dock(const Program& _program, uint32_t _pins = PinStereo);
		~Dock();

		bool ready() const { return m_ready; }

		// X memory, as the module's SHI command 1 (write) and 8 (read) do it
		void write(uint32_t _addr, uint32_t _value);
		uint32_t read(uint32_t _addr) const;
		void setPins(uint32_t _pins);

		// frames from an input sample to its output: the ESAI's queues and the program's own (measured)
		static constexpr int Latency = 12;

		// stereo in, stereo out, interleaved, at SampleRate. The output lags the input by Latency frames.
		// When only the dry signal has come out for some seconds the DSP rests, its LFOs too, until an input that goes
		// into the delay, or a call of write, setPins or clearDelay
		void process(const float* _in, float* _out, size_t _frames);

		uint64_t frames() const { return m_frames; }

		// empties the delay line at once, as the program's clear (X:$57) does. That one fills the SRAM by DMA, which the
		// emulator takes 5 to 8 ms for, within one frame
		void clearDelay();

	private:
		static constexpr uint32_t SramFirst = 0x200000, SramWords = 0x80000;
		static constexpr uint32_t InternalWords = 0x10000;	// X and Y below this: the DSP's own memory, with room

		using Frame = std::array<uint32_t, 2>;

		// a queue that never allocates. What has gone through it stays readable for a while
		class Queue
		{
		public:
			size_t size() const { return m_write - m_read; }
			void push(const Frame& _f) { m_frames[m_write++ % Size] = _f; }
			Frame pop() { return size() ? m_frames[m_read++ % Size] : Frame{0, 0}; }
			void skip(uint32_t _n) { m_read += _n; }
			void rewind(uint32_t _n) { m_read -= _n; }
			const Frame& pushed(uint32_t _ago) const { return m_frames[(m_write - _ago) % Size]; }	// 1: the last one
		private:
			static constexpr uint32_t Size = 128;	// a power of two. Room for a piece and twice the latency
			std::array<Frame, Size> m_frames{};
			uint32_t m_read = 0, m_write = 0;
		};
		static constexpr size_t Piece = 64;		// frames processed at once at most

		void step(uint32_t _instructions);
		void run(size_t _frames);				// until that many frames have come out
		void warmUp();							// runs every block once (see dock.cpp)
		void processPiece(const float* _in, float* _out, uint32_t _frames);

		// rest (see dock.cpp)
		bool inputOnlyDry() const;				// the input reaches nothing but the dry signal
		bool settled() const;					// nothing glides
		void dryOnly(float* _out, uint32_t _frames) const;	// the output for the last inputs, where they are all there is
		void lookForRest(const float* _out, uint32_t _frames);
		void disturb();							// the DSP is needed: ends a rest, or puts it off

		std::unique_ptr<dsp56k::DefaultMemoryValidator> m_validator;
		std::unique_ptr<dsp56k::Peripherals56362> m_periphX;
		std::unique_ptr<dsp56k::PeripheralsNop> m_periphY;
		std::unique_ptr<dsp56k::Memory> m_mem;
		std::unique_ptr<dsp56k::DSP> m_dsp;
		Queue m_in, m_out;
		size_t m_framesWanted = ~size_t(0);	// run() ends when this many are in m_out
		bool m_ready = false;
		uint64_t m_frames = 0;

		bool m_resting = false;
		uint64_t m_idle = 0;		// frames since the DSP was last needed
		uint32_t m_looked = 0;		// words of the delay line found silent
	};
}
