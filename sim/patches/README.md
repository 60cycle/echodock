# Local changes to dsp56300

`dsp56300-dl4.patch` applies to dsp56300 at commit 5694221 (GPLv3, https://github.com/dsp56300/dsp56300).
Apply with `git -C third_party/dsp56300 apply ../../sim/patches/dsp56300-dl4.patch`.

1. `SHI::setCallbackPoll` (shi.h/.cpp): a host hook, called when the DSP reads HCSR while its receive FIFO is
   empty. The DL4 busy-waits for the next SPI word inside its SHI interrupt, a long interrupt during which the
   emulator runs no peripherals; the hook lets the host (the emulated 8051) clock the word in.
2. `SHI::exchange(word, raiseInterrupt = true)`: a word delivered while the DSP polls must not raise the receive
   interrupt again. The emulator queues it as an event and would serve it after the word has been taken.
3. `DmaChannel::setDCR` (dma.cpp): writing the same DCR again with DE set finishes the pending DE-triggered transfer
   and starts the next. The DL4 moves one delay-line word per DCR write inside its audio interrupt.

4. `Jit::checkModeChange` (jit.cpp/.h): the JIT keeps the last four sets of the registers its mode is made of (the
   M registers and some bits of the SR) with the mode that came out of them, and works the mode out only for a set
   it has not seen. After code that wrote the SR and no M register it compares the SR's bits only. A block that may
   change the mode jumps to the check at its end, where it was wrapped in a function of its own.
5. `Peripherals56362(…, _audioRingBuffers = true)` (peripherals.h/.cpp, esai.h/.cpp, esxi.h, audio.cpp,
   dsp56kBase/ringbuffer.h): with `false` the ESAI is made without its two rings of audio frames, 42 MB that a host
   with its own frame callbacks never uses.
6. `JitBlockChain` (jitblockchain.cpp): the tables that each JIT mode keeps over program memory are mapped in blocks of
   64 KB. With the larger ones a new mode cost some 225 page faults in one audio block. The interpreter's opcode cache
   (dsp.cpp) is made when the interpreter first runs.
7. DMA (dma.cpp/.h, memory.cpp/.h): a DE-triggered single word that is moved again and again takes a short path. With
   `Dma::setInstantWords(true)` it is done at once, without its two instructions of delay, and the waits for a channel
   (`jclr #0..5,x:M_DSTR,*`) are left out of the generated code. Off by default.
8. Peripheral registers (peripherals.h/.cpp, jitmem.cpp): generated code that knows the address calls a function for that
   one register, or stores the value itself where a write does nothing else.
9. `JitTrampoline::execUntilStopped` and `stop` (jittrampoline.cpp/.h): runs until a callback of the audio port says that
   the frames asked for are out, instead of block by block from the host.
10. `JitConfig` (jitconfig.h, jitblock.cpp, jitops*.cpp), each with the emulator's behaviour as its default:
    `chainLongInterruptBlocks` (blocks of a long interrupt jump to each other), `countCycles` (the cycle counter can be
    left out), `ccrReadAcrossBranches` (no code for flags of the CCR that nothing reads).
11. Fixes met on the way: the CCR is brought up to date in front of a branch of which only one side is linked, and in
    front of a NORM.

7 and `ccrReadAcrossBranches` rest on what the program does; `core/dock.cpp` says why each holds for Echo Park's.
Unit tests for 3 and 7 are in unittests.cpp.

Anything distributed with these changes is GPLv3 and must ship this source.
