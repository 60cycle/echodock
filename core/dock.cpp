// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 Patrick Demichiel
#include "dock.h"

#include <algorithm>
#include <cmath>

#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/jit.h"
#include "dsp56kEmu/memory.h"
#include "dsp56kEmu/peripherals.h"
#include "dsp56kEmu/shi.h"

namespace ep
{
	namespace
	{
		constexpr uint32_t g_extal = 3686400;

		uint32_t toDsp(float _f)
		{
			_f = std::clamp(_f, -1.0f, 0.99999988f);
			return static_cast<uint32_t>(static_cast<int32_t>(_f * 8388608.0f)) & 0xffffff;
		}

		int32_t extend(uint32_t _w)
		{
			return static_cast<int32_t>(_w << 8) >> 8;
		}

		float fromDsp(uint32_t _w)
		{
			return static_cast<float>(extend(_w)) / 8388608.0f;
		}

		// Rest: where nothing but the dry signal comes out, and nothing is left in the delay line, process makes the
		// output itself and the DSP stands still. That is so in bypass, and in silence. Silence isn't zero there: the
		// program's rounding keeps a few LSB going round the delay line for ever, the more the higher Repeat is (3 to 7 at
		// the middle, 20 at 0.7 on Analog)
		constexpr uint32_t g_silent = 32;			// at most this far from zero: -108 dB
		constexpr auto g_idleFrames = static_cast<uint64_t>(5 * Dock::SampleRate);	// envelopes and filters have settled
		constexpr uint32_t g_lookWords = 32;		// of the delay line per frame: twice through it takes 0.8 s
	}

	Dock::Dock(const Program& _program, const uint32_t _pins)
	{
		m_validator = std::make_unique<dsp56k::DefaultMemoryValidator>();
		// the frames go through the two callbacks set below: the ESAI is made without its own rings of frames, 42 MB
		// that were filled with zeros here and never used
		m_periphX = std::make_unique<dsp56k::Peripherals56362>(nullptr, false);
		m_periphY = std::make_unique<dsp56k::PeripheralsNop>();
		// X/Y from $200000 up is the dock's SRAM (AAR0 $240000, AAR1 $200000): 512 KB, one byte per bus address. The clear (X:$57) runs one word past its end
		m_mem = std::make_unique<dsp56k::Memory>(*m_validator, 0x300000, 0x800000, 0x200000);
		m_dsp = std::make_unique<dsp56k::DSP>(*m_mem, m_periphX.get(), m_periphY.get());
		m_periphX->setDeviceId(0x364);
		m_periphX->disableTimers(true);			// the program never touches them

		auto cfg = m_dsp->getJit().getConfig();
		cfg.dynamicFastInterrupts = true;
		cfg.chainLongInterruptBlocks = true;	// all the work is done in the interrupt of the audio port
		cfg.countCycles = false;				// the audio port runs by the instruction counter
		// The program has 17 instructions with a condition, each at most two behind its compare, and no other that reads
		// the CCR: no ADC, SBC or move from the SR. To be checked again for another program, see KnownImages
		cfg.ccrReadAcrossBranches = false;
		cfg.supportBranchAtLoopEnd = true;		// P:$195: a BSR ends the DO loop of the parameter smoothers
		m_dsp->getJit().setConfig(cfg);

		m_periphX->getEsaiClock().setExternalClockFrequency(g_extal);
		m_periphX->getEsaiClock().setSamplerate(static_cast<uint32_t>(SampleRate));
		m_periphX->getPortC().hostWrite(_pins);

		// the program reads no DCR, and of DSTR only the bits that tell that a channel is done (P:$1BD, $296, $2BC..$391).
		// It starts channels 0 and 5 by DE, without an interrupt or a second channel at their end
		m_periphX->getDMA().setInstantWords(true);

		auto& esai = m_periphX->getEsai();
		esai.setReadRxCallback([this](uint64_t& _idx, dsp56k::Audio::RxFrame& _f)
		{
			_f.resize(2);
			const auto fr = m_in.pop();
			_f[0] = {fr[0], 0, 0, 0};
			_f[1] = {fr[1], 0, 0, 0};
			++_idx;
		});
		esai.setWriteTxCallback([this](uint64_t& _idx, const dsp56k::Audio::TxFrame& _f)
		{
			m_out.push({_f.size() > 0 ? _f[0][0] : 0, _f.size() > 1 ? _f[1][0] : 0});
			++_idx;
			if (m_out.size() >= m_framesWanted)
				m_dsp->getJit().getTrampoline().stop();		// run() returns
		});

		for (size_t i = 0; i < _program.words.size(); ++i)
			m_mem->set(dsp56k::MemArea_P, static_cast<dsp56k::TWord>(i), _program.words[i]);
		// The JIT's table of code starts empty on macOS and grows to the highest address it has been told of. Without this
		// the DSP's first instruction goes through a null pointer there (elsewhere the table covers all of P from the start)
		m_dsp->clearOpcodeCache(static_cast<dsp56k::TWord>(_program.words.size() - 1));
		m_dsp->setPC(0);
		// a write to these only stores the value once they have been written, and the JIT compiles it as that
		m_periphX->getDMA().setDSR(0, 0);
		m_periphX->getDMA().setDDR(0, 0);

		// the program sets up its peripherals, enables SHI and waits for the module's parameters
		for (int i = 0; i < 2000 && !m_ready; ++i)
		{
			step(1000);
			m_ready = m_periphX->getSHI().isEnabled();
		}
		if (!m_ready)
			return;
		step(20000);
		warmUp();
		std::vector<float> in(2 * 256, 0.0f), out(2 * 256);
		for (int i = 0; i < 8; ++i)
			process(in.data(), out.data(), 256);
	}

	void Dock::warmUp()
	{
		// The JIT compiles each block of the program the first time it runs, which takes milliseconds: in a host's
		// audio thread, longer than its buffer. So every block runs here once, the delay engine on (X:$0C) with each
		// mode the controller uses (X:$4A, NOTES.md), on noise and then on silence. Then the program's memory is put
		// back as it was, and the delay line emptied: the blocks that only run in their mode (Ducking's gain, Swell's
		// envelope) keep their state until then, and would start from what this left
		auto* const x = m_mem->getMemAreaPtr(dsp56k::MemArea_X);
		auto* const y = m_mem->getMemAreaPtr(dsp56k::MemArea_Y);
		const std::vector<dsp56k::TWord> keptX(x, x + InternalWords), keptY(y, y + InternalWords);
		write(0x3C, 2000 * 32);		// a delay time, so that the heads read somewhere
		write(0x0C, 1);
		std::vector<float> noise(2 * 512), silence(2 * 1024, 0.0f), out(2 * 1024);
		uint32_t seed = 1;
		for (auto& v : noise)
		{
			seed = seed * 1664525u + 1013904223u;
			v = 0.25f * (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f);
		}
		for (const uint32_t mode : {0x000u, 0x001u, 0x002u, 0x40Cu, 0x100u, 0x010u, 0x020u, 0x040u, 0x0C0u})
		{
			write(0x4A, mode);
			process(noise.data(), out.data(), 512);
			process(silence.data(), out.data(), 1024);
		}
		process(silence.data(), out.data(), 1024);
		std::copy(keptX.begin(), keptX.end(), x);
		std::copy(keptY.begin(), keptY.end(), y);
		clearDelay();
	}

	void Dock::clearDelay()
	{
		disturb();
		// what X:$57 has the program fill by DMA, one word past the SRAM's end. From $200000 up, X and Y show P's words
		// (the memory is set up bridged): written here directly, they skip the emulator's per-word path
		auto* const p = m_mem->getMemAreaPtr(dsp56k::MemArea_P);
		std::fill(p + SramFirst, p + SramFirst + SramWords + 1, 0u);
	}

	Dock::~Dock() = default;

	void Dock::step(const uint32_t _instructions)
	{
		const auto target = m_dsp->getInstructionCounter() + _instructions;
		uint64_t execs = 0;
		while (m_dsp->getInstructionCounter() < target && execs++ < 4ull * _instructions)
			m_dsp->exec();
	}

	void Dock::run(const size_t _frames)
	{
		if (m_out.size() >= _frames)
			return;
		// stops right after the block of DSP code in which the last frame goes out: the program then waits for the next
		// sample, so what the controller writes next comes between two samples. The limit is for a program that puts
		// out nothing any more, a frame takes 30 to 50 blocks
		m_framesWanted = _frames;
		m_dsp->getJit().getTrampoline().execUntilStopped(m_dsp.get(), 20000 * static_cast<int64_t>(_frames + 1));
		m_framesWanted = ~size_t(0);
	}

	void Dock::write(const uint32_t _addr, const uint32_t _value)
	{
		disturb();
		m_mem->set(dsp56k::MemArea_X, _addr, _value & 0xffffff);
	}

	uint32_t Dock::read(const uint32_t _addr) const
	{
		return m_mem->get(dsp56k::MemArea_X, _addr);
	}

	void Dock::setPins(const uint32_t _pins)
	{
		disturb();
		m_periphX->getPortC().hostWrite(_pins);
	}

	void Dock::process(const float* _in, float* _out, const size_t _frames)
	{
		for (size_t done = 0; done < _frames; done += Piece)
			processPiece(_in + 2 * done, _out + 2 * done, static_cast<uint32_t>(std::min(_frames - done, Piece)));
		m_frames += _frames;
	}

	void Dock::processPiece(const float* _in, float* _out, const uint32_t _frames)
	{
		uint32_t sound = 0;
		for (uint32_t i = 0; i < _frames; ++i)
		{
			const Frame fr{toDsp(_in[2 * i]), toDsp(_in[2 * i + 1])};
			sound |= fr[0] | fr[1];
			m_in.push(fr);
		}
		const bool idle = !sound || inputOnlyDry();
		if (!idle)
			disturb();
		if (m_resting)
		{
			dryOnly(_out, _frames);
			m_in.skip(_frames);
			return;
		}

		run(_frames);
		for (uint32_t i = 0; i < _frames; ++i)
		{
			const auto fr = m_out.pop();
			_out[2 * i] = fromDsp(fr[0]);
			_out[2 * i + 1] = fromDsp(fr[1]);
		}
		if (idle)
			lookForRest(_out, _frames);
	}

	void Dock::dryOnly(float* _out, const uint32_t _frames) const
	{
		// as the program does it (P:$27E, $28B): the product cut to 24 bits, and limited
		const int64_t gain = extend(read(0x3F));
		for (uint32_t i = 0; i < _frames; ++i)
			for (size_t c = 0; c < 2; ++c)
			{
				const auto v = std::min<int64_t>((extend(m_in.pushed(_frames + Latency - i)[c]) * gain) >> 23, 0x7fffff);
				_out[2 * i + c] = static_cast<float>(v) / 8388608.0f;
			}
	}

	bool Dock::inputOnlyDry() const
	{
		// The delay engine runs (X:$0C) and takes nothing in (X:$43). Of the blocks before that, the gain stage (X:$07)
		// and Swell (bit 0) change the dry signal too, and Ducking (bit 8) follows the input's level
		return read(0x43) == 0 && read(0x0C) != 0 && !(read(0x07) & 1) && !(read(0x4A) & 0x101);
	}

	bool Dock::settled() const
	{
		// what the program glides (P:$406): the delay time, the levels, the amplitude LFO's rate
		for (uint32_t a = 0x3C; a <= 0x44; a += 2)
			if (read(a) != read(a + 1))
				return false;
		return true;
	}

	void Dock::lookForRest(const float* _out, const uint32_t _frames)
	{
		float dry[2 * Piece];
		dryOnly(dry, _frames);
		for (uint32_t i = 0; i < 2 * _frames; ++i)
			if (std::abs(_out[i] - dry[i]) > g_silent / 8388608.0f)
				return disturb();
		m_idle += _frames;
		if (m_idle < g_idleFrames || !settled())
			return;
		// The output doesn't show an echo still to come from a long delay, or any with Mix at 0. So it looks through the
		// delay line, a little at a time, and once more for what the program has copied to behind the first look. Where
		// the repeats gain more than unity (X:$11) even a -1 grows in time: nothing at all may be left there
		const auto first = m_looked % SramWords, words = std::min(g_lookWords * _frames, SramWords - first);
		const auto* const line = m_mem->getMemAreaPtr(dsp56k::MemArea_P) + SramFirst + first;
		const uint32_t silent = read(0x11) > 0x200000 ? 0 : g_silent;
		uint32_t loud = 0;
		for (uint32_t i = 0; i < words; ++i)
			loud |= ((line[i] + silent) & 0xffffff) > 2 * silent;
		m_looked = loud ? 0 : m_looked + words;
		m_resting = m_looked == 2 * SramWords;
	}

	void Dock::disturb()
	{
		m_idle = 0;
		m_looked = 0;
		if (!m_resting)
			return;
		// back to work, first on the last inputs once more: the DSP and the queues then hold what they would have held
		m_resting = false;
		m_in.rewind(Latency);
		run(m_out.size() + Latency);
		m_out.skip(Latency);
	}
}
