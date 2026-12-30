# Real-time applications
Papaya Mango provides hardware resources for time-sensitive musical applications. The application is responsible for configuring those resources, meeting its deadlines and keeping control or display activity from disrupting the output.

## Timing
Use hardware timers or a dedicated timebase rather than a foreground loop to drive regular output updates. Define the required sample cadence, check timer and bus clock divisors, and calculate the execution budget. For example, a 20 kHz output update has a 50 microsecond period; with a 100 MHz core clock this is 5,000 cycles, including peripheral transactions and interrupt interference.

Measure worst-case execution time, interrupt lateness, skipped output updates and queue saturation. An average CPU-load percentage cannot prove that every deadline is met. Verify long-term tempo against an independent time reference and account for timer wraparound, transport changes and external synchronization.

Keep real-time code bounded. Avoid blocking operations, memory allocation, display drawing, file transfers, formatting or long critical sections in the sample callback. Publish control changes and coherent input snapshots at defined frame boundaries.

The default crystal profile uses a 25 MHz crystal and PLL for a nominal 100 MHz core, 50 MHz APB1 and 100 MHz APB2. An optional 16 MHz profile is also available. Choose a processing cadence, timer and priority appropriate to your application. The TIM2 helper accepts an explicit cycle period, while TIM5 provides an optional 1 MHz timebase; applications may also own their own timer interrupts. Both clocks share the oscillator and therefore cannot correct its absolute frequency.

The DAC accepts caller-owned calibrated frames or raw 12-bit codes; its optional caller-owned calibration curve removes repeated nonlinear anchor computation while preserving the exact quantized result; applications can generate them dynamically, use their own tables or update asynchronously. The optional exclusive writer uses a cycle deadline and latches only after all eight words complete. The application decides whether to continue or stop after missed periods or overruns. A transfer failure retains the previous output and requires recovery, not a catch-up burst. Actual timing, mixed peripheral load, oscillator accuracy and external sync require physical verification.

## Shared peripherals
The DAC and external NOR share SPI1. Transactions are mutually exclusive and may use different data frame widths. A shared bus needs explicit ownership, safe chip-select states, a verified idle state before reconfiguration and a bounded handoff before the DAC deadline. SPI2 handles display output independently but still consumes CPU and bus resources. RGB565 uses 16-bit writes without raising the wire clock. Cooperative fill/blit slices let foreground applications service MIDI and controls between bounded transfers. Choose a measured pixel budget: full-screen synchronous draws can exceed the MIDI RX queue service window (about 41 ms at maximum wire throughput). ADC DMA uses two alternating four-channel scan buffers. The CV reader checks the active half before and after copying, with a bounded copy interval; it never exposes a partial scan, and reports a fault if acquisition fails.

The SDK permits read-only calibration access before DAC initialization. Once DAC ownership starts, SPI1 is dedicated to output frames. The optional storage session can acquire it only after DAC shutdown at calibrated zero and release. Do not access shared storage from the real-time path.

## CV accuracy and calibration
Physical voltage and raw converter codes are distinct. Use calibrated voltage values, explicit output ranges and the board's documented signal direction. Preserve device-specific calibration and report unavailable or invalid calibration; do not present uncalibrated results as accurate voltage measurements. Applications must not reset or rewrite system calibration data. The loader validates existing records and exposes calibrated conversions and masks without publishing factory procedures. The DAC initializes at commanded zero only after all eight output curves validate. A bus fault prevents a partial latch but cannot guarantee the last output is zero.

## Application data
The optional [Storage API](STORAGE.md) provides UUID-scoped, versioned records and transactional saves with global capacity limits. Raw persistent storage writes are not supported. Do not erase flash, reuse existing preset regions or write device-level data. Consult [platform compatibility](PLATFORM_CONTRACT.md).

## MIDI and transport
MIDI input/output is a finite-bandwidth serial interface. Handle realtime messages independently of longer messages, keep queues bounded, monitor overflow and define note-off/transport stop behavior. Standard MIDI CC values are 7-bit; do not treat them as equivalent to the resolution of the CV converter. The preview USART1 driver separates time-stamped RX bytes and FIFO TX into bounded interrupt queues; foreground parses complete messages. Queue loss is reported and invalidates running status. TX does not prioritize realtime bytes, and IRQ latency/throughput must be measured before using it for clock synchronization.

See [application validation](VALIDATION_AND_RELEASE.md) for suggested test coverage.
