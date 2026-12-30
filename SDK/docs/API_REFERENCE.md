# API reference
The static Papaya SDK libraries implement these functions. Include headers from `include/papaya/`. Check the SDK version when building or distributing an application.

## Status codes
All functions returning `papaya_status_t` use these values.

| Code | Meaning |
|---|---|
| `PAPAYA_OK` | Completed successfully |
| `PAPAYA_INVALID_ARGUMENT` | Parameter outside the supported range |
| `PAPAYA_NOT_INITIALIZED` | Required initialization has not completed |
| `PAPAYA_TIMEOUT` | Hardware or counter did not respond within a bounded wait |
| `PAPAYA_BUSY` | No coherent CV snapshot, complete MIDI message, TX space or available DAC ownership; retry later |
| `PAPAYA_IO_ERROR` | Peripheral transaction failed or MIDI RX data loss (parser resynchronized) |
| `PAPAYA_CALIBRATION_UNAVAILABLE` | Required calibration record or validated channel data is unavailable |

Check return values before using a driver. Public functions are foreground-only unless explicitly documented for a single real-time writer. MIDI uses an internal interrupt service. Analog outputs are initialized only when explicitly requested by the application.

## Platform — platform.h

| Function | Parameters / result |
|---|---|
| `papaya_platform_init()` | Configures the selected clock profile and cycle counter; returns status. Call first; successful initialization is idempotent. |
| `papaya_platform_ready()` | Returns true after successful initialization. |
| `papaya_cycles()` | Returns wrapping unsigned 32-bit cycle counter (0 before init). Subtract unsigned timestamps for intervals shorter than a wrap (about 268 s at 16 MHz or 42.9 s at 100 MHz). |
| `papaya_core_hz()` | Returns nominal core frequency in Hz, or 0 before init. Not a calibrated tempo reference. |
| `papaya_delay_ms(ms)` | Foreground delay, 0–1000 ms, returning status. Uses the nominal selected clock; not for musical scheduling. |

Two link-time clock profiles are available: `papaya` (25 MHz crystal, PLL to 100 MHz) and `papaya_hsi` (16 MHz HSI). Link exactly one. Both expose the same hardware APIs. The crystal profile adjusts peripheral dividers and fails initialization if clock startup fails; it has no silent HSI fallback. Actual crystal accuracy still needs measurement.

## Display — display.h

| Function | Parameters / result |
|---|---|
| `papaya_display_init()` | Requires platform initialization. Configures SPI2 and ST7789, clears screen and enables backlight; returns status. |
| `papaya_display_fill_rect(x,y,w,h,color)` | Unsigned coordinates and size in pixels. Origin (0,0), screen 240×240. Rectangle must have nonzero size and fit entirely on-screen. Color is a 16-bit RGB565 value. Returns status. |
| `papaya_display_rect(x,y,w,h,color)` | One-pixel outline; thin rectangles collapse to a fill. |
| `papaya_display_line(x0,y0,x1,y1,color)` | Inclusive endpoints; consecutive pixels on a row or column share a transfer window. |
| `papaya_display_blit(x,y,w,h,pixels,stride,count)` | Row-major RGB565 image; stride/count in 16-bit pixels. Supports padded rows and caller-owned subregions. |
| `papaya_display_fill_slice(x,y,w,h,color,budget,cursor)` | Cooperative fill, at most budget pixels per call. |
| `papaya_display_blit_slice(x,y,w,h,pixels,stride,count,budget,cursor)` | Cooperative RGB565 blit with the same buffer validation as blit. |
| `papaya_display_blit_mono(x,y,w,h,bits,stride,count,foreground,background)` | One bit per pixel, MSB first; stride/count in bytes. Each row starts on a byte boundary. |
| `papaya_display_text(x,y,font,text,length,scale,foreground,background)` | Opaque single-line text, explicit byte length and integer scale. Caller chooses font and layout. |

Drawing operations require the whole region to fit the panel. Commands use 8-bit SPI2 transfers, while RGB565 pixels use one MSB-first 16-bit transfer; wire format and SPI clock are unchanged. Invalid geometry, missing glyphs or insufficient buffers are rejected before drawing. No framebuffer or dynamic allocation is required. Use small dirty regions or the cooperative slice APIs to keep foreground latency bounded. Slices are synchronous only for the current bounded region: set a caller-owned uint32 cursor to zero, keep geometry and data stable, call with a nonzero pixel budget until cursor equals w*h. Each successful call advances the cursor, including across partial rows; a completed cursor is a no-op. A failure leaves the cursor unchanged; after recovering the display, restart interrupted drawing from zero. Service controls, MIDI and other foreground tasks between slices. No framebuffer, background task or DMA channel is reserved. A timeout switches off the backlight and invalidates the display state; call display initialization again to recover. Color ordering and panel orientation need on-device verification.

### Bitmap fonts
`papaya_font_t` describes a caller-owned fixed-cell bitmap: width, height, glyph count, first byte code, bitmap pointer and available bytes. Glyphs are consecutive; each glyph has `height` rows of `ceil(width/8)` bytes, MSB first. The optional `papaya_font_5x7` provides printable ASCII in 6×7 cells, including one spacing column. Supply other bitmap fonts or draw custom layouts with the bitmap and line APIs.

```c
papaya_display_text(12, 12, &papaya_font_5x7, "Hello", 5, 2, 0xFFFF, 0);
```

Text is byte-indexed; applications may implement their own character encoding, proportional layout or image rendering.

## Controls — controls.h

| Function | Parameters / result |
|---|---|
| `papaya_controls_init()` | Configures encoder and button inputs, samples current state; requires platform initialization. |
| `papaya_controls_poll(event)` | Writes a `papaya_controls_event_t` into a non-null caller-owned buffer on success; returns status. Poll at least every 1 ms during input-sensitive work. No hardware event queue. |

| Event field | Meaning |
|---|---|
| `rotation` | -1, 0 or +1; one event per complete quadrature cycle. Skipped/invalid transitions reset partial movement. Direction/detent count require physical verification. |
| `held` | Bitmask of current debounced button state. |
| `pressed` / `released` | Bitmasks of newly detected state changes; zero when no edge occurred in this poll. |

Button bits: `PAPAYA_BUTTON_ENCODER` (1), `PAPAYA_BUTTON_FN` (2). Debounce interval is nominally 20 ms. A button held during initialization is reported as held without a synthetic press. Long synchronous display work can delay polling; applications should draw small dirty areas.

## Hardware time — time.h
TIM5 is reserved by this driver. Its free-running 32-bit counter advances at a nominal 1 MHz using the selected platform clock, independently of foreground work.

| Function | Parameters / result |
|---|---|
| `papaya_time_init()` | Requires initialized platform. Starts TIM5; returns status. |
| `papaya_time_us(now)` | Writes the current count to a non-null uint32 pointer on success. Wraps about every 71.6 minutes. |
| `papaya_periods_due(now,period,anchor,count)` | Nonzero period in microseconds; distinct uint32 pointers. On success advances the caller's existing anchor by all complete elapsed periods and returns their count through count. Poll within one full timebase wrap from anchor. |

Set anchor to the current timestamp before scheduling. A count greater than one identifies elapsed periods that the caller has not serviced; the app decides how to handle missed work. The helper does not generate interrupts or output edges. Nominal oscillator time is not a calibrated absolute tempo reference.

## CV input — cv.h
ADC1 and DMA2 Stream0 Channel0 are reserved. Four 12-bit raw samples are acquired in hardware in A/B/C/D order with two alternating scan buffers.

| Function | Parameters / result |
|---|---|
| `papaya_cv_init()` | Requires initialized platform. Starts continuous acquisition and waits for complete scans; returns status. |
| `papaya_cv_read(snapshot)` | Non-null caller-owned snapshot. Returns the latest coherent completed scan, or BUSY if no safe copy is available. On I/O fault acquisition stops. Output is written only on success. |
| `papaya_cv_stop()` | Stops initialized ADC/DMA acquisition; returns status. |

`papaya_cv_snapshot_t.raw[4]` contains converter codes 0–4095. Positive input voltage decreases the raw code. `captured_cycles` records the read time using the wrapping core cycle counter, not the analog sample time. Repeated reads can return the same scan; the channels are scanned sequentially, not simultaneously. Use the calibration API below for voltage conversion. Reinitialize after a fault; do not use a snapshot returned with a failed status.

## MIDI — midi.h
USART1 uses the module's TRS MIDI interface at 31,250 bps, 8N1. Initialize the platform and timebase before MIDI. The driver owns and enables IRQ 37 without changing the global interrupt mask or unrelated pending interrupts, and uses a 128-byte RX queue and a 128-byte TX queue. Each RX byte carries a TIM5 timestamp. Initialize MIDI before time-sensitive output; choose timer interrupt priority to suit the application. The application must enable global interrupts when ready (for example, `__asm volatile("cpsie i" ::: "memory");`). This is intentional: earlier preview builds enabled global interrupts during MIDI initialization.

| Function | Parameters / result |
|---|---|
| `papaya_midi_init()` | Configures USART1 and its interrupt; returns status. Successful initialization is idempotent. |
| `papaya_midi_read(event)` | Non-null caller-owned event. Parses up to 32 queued bytes per call; returns OK for one message, BUSY if no complete message, IO_ERROR after loss (queue discarded, parser reset). Event written only on OK. |
| `papaya_midi_send(status,data1,data2)` | Enqueues one complete supported message or returns BUSY without a partial enqueue. Status is the MIDI wire status including channel nibble; data bytes must be 0–127. Unused data arguments are ignored. |
| `papaya_midi_stats(stats)` | Non-null caller-owned snapshot of individually sampled counter values; returns status. |
| `papaya_midi_stop()` | Stops USART1 after TX queue and shift register are empty; BUSY while transmission remains. Send required note-offs before stopping. RX is discarded on next initialization. |

An event has `timestamp_us` (ISR capture time of final byte, wrapping TIM5 units), `status`, `data_count` (0–2), `data1`, and `data2`. A channel number 0–15 is encoded in the low status nibble (visible channels 1–16). Note-on with velocity zero is returned unchanged. Channel voice messages, running status, system common (F1/F2/F3/F6), and realtime (F8/FA/FB/FC/FE/FF) are supported. Realtime bytes do not interrupt parser state; SysEx payloads and undefined statuses are ignored. SysEx transfer is not implemented.

Statistics: `rx_bytes` counts successfully received UART bytes including bytes dropped on queue overflow; `rx_lost` counts receiver error/overflow occurrences, not necessarily the exact number of missing wire bytes; `rx_errors` counts UART errors; `tx_bytes` counts bytes written to the transmit register, and `tx_rejected` counts messages rejected for queue capacity. Counters wrap at 32 bits and reset on initialization. TX is ordered FIFO; the driver does not prioritize realtime messages or implement a calibrated MIDI clock master. Applications must poll frequently and explicitly handle lost messages and note cleanup.

## Calibration — calibration.h
Applications may read existing device calibration without changing it. Call the loader before DAC initialization or starting real-time work.

| Function | Parameters / result |
|---|---|
| `papaya_calibration_load()` | Reads the device's calibration and caches a validated record. Returns status; success does not imply all channels are valid. No persistent writes. Subsequent calls after success return the cached data. |
| `papaya_calibration_info(info)` | Non-null caller-owned status structure. Requires loaded calibration. |
| `papaya_calibration_input_mv(channel,raw,mv)` | Input index 0–3, raw code 0–4095, non-null int32 output in millivolts, bounded to -10000..10000. Returns status; output is written only on success. |

The info structure provides `output_valid_mask` (eight channels), `input_valid_mask` (four channels), plus masks indicating validated extended output correction and input calibration. Check the corresponding bit before using any channel. Unsupported, missing or structurally invalid records do not enable DAC. Optional correction data that claims to be valid but fails validation marks its output channel unavailable rather than silently discarding the correction.

## DAC — dac.h
Four dual-channel converters are controlled through SPI1 and a shared latch. The foreground driver and exclusive writer interface operate independently of any timer.

| Function | Parameters / result |
|---|---|
| `papaya_dac_init(ranges)` | Array of eight range enums, one per output CH1–CH8. Requires loaded, valid calibration for all eight channels. Configures the DAC and latches a calibrated 0 V frame; returns status. Once selected, ranges stay fixed until reset. |
| `papaya_dac_write(mv)` | Eight signed millivolt values. Each value must fit its configured range; the entire frame is validated before writing. Successful transfer latches all channels together. |
| `papaya_dac_zero()` | Requests calibrated zero on all initialized channels. Returns status. |
| `papaya_dac_encode(channel,mv,code)` | Convert one channel to a calibrated 12-bit code; validates the configured voltage range. No hardware transfer. |
| `papaya_dac_encode_frame(mv,codes)` | Convert an eight-channel millivolt frame into caller-owned codes; output array changes only on success. |
| `papaya_dac_prepare_curve(channel,curve)` | Prepare an optional caller-owned `papaya_dac_curve_t` from the configured range and validated calibration after DAC initialization; foreground only. |
| `papaya_dac_curve_encode(curve,mv,code)` | Pure conversion with the prepared immutable curve, including inside an ISR. Same voltage bounds and exact 12-bit codes as the regular encoder. |
| `papaya_dac_write_codes(codes)` | Write eight raw 12-bit codes synchronously in foreground. |
| `papaya_dac_acquire()` / `papaya_dac_release()` | Claim/release an exclusive writer session in foreground. Ordinary writes and initialization return BUSY while claimed. Stop the writer before releasing. |
| `papaya_dac_write_codes_until(codes,deadline_cycles)` | Deadline-aware transfer in the claimed single writer context, including a custom ISR. Deadline is a wrapping DWT timestamp less than half a counter wrap ahead. Returns TIMEOUT if the remaining budget is insufficient. |

Raw code APIs accept 0–4095 without requantization; they bypass calibrated voltage range conversion. The developer must verify actual voltage limits. Buffers belong to the caller, and can be generated dynamically or taken from a lookup table of any size. For dynamic calibrated voltages in an ISR, prepare a curve once outside it. A curve stores 181 corrected points (or four linear anchors) and the configured range; `sizeof(papaya_dac_curve_t)` is the storage cost per selected channel, not a mandatory SDK allocation. The cached converter uses the same interpolation and rounding as the regular path, does not change calibration or the output cadence, and does not touch the DAC hardware. Do not modify or use an unprepared curve. Measure conversion and transfer cost before choosing a real-time cadence. No scheduler is required. The timed transfer briefly masks interrupts for the final latch deadline check/pulse; it never waits indefinitely.

Ranges: `PAPAYA_DAC_0_5V` (0..5000 mV), `PAPAYA_DAC_0_10V` (0..10000 mV), `PAPAYA_DAC_BIPOLAR_5V` (-5000..5000 mV). Out-of-range commands are rejected, not silently clipped. All eight commands must complete before latching. A bus failure invalidates the driver and leaves the last latched frame rather than latching incomplete data; there is no guarantee that physical voltage is zero. Recover only with a successful reinitialization using the same ranges. Physical voltage accuracy, startup transient and output timing still require bench qualification.

## Optional periodic timer — timer.h

TIM2 is a general-purpose 32-bit timer helper, not a DAC scheduler. It is linked only when used and does not reserve TIM3 or TIM5. Applications may use their own hardware timers, interrupt handlers, DMA, event scheduling or foreground loop instead.

| Function | Parameters / result |
|---|---|
| `papaya_timer_start(period_cycles,priority,callback,context)` | Start TIM2 at the requested period (2–`PAPAYA_TIMER_MAX_PERIOD`, 0x7FFF0000 core cycles), with priority field 0–15. Requires initialized platform. Context must remain valid; global interrupt mask is preserved. |
| `papaya_timer_stats(stats)` | Coherent foreground snapshot of callbacks, missed periods, overruns, maximum entry/work cycles, period and running/timebase status. |
| `papaya_timer_stop()` | Stop TIM2; no DAC or other driver is modified. |

The actual nominal rate is core frequency divided by the integer period; e.g. use a larger period for control, a shorter period for audio. Hardware representability does not guarantee that any chosen ISR or DAC rate is serviceable. For rates not exactly representable by the divider, account for the resulting nominal frequency or implement a fractional/custom timing method.

The callback receives a nominal sample index, elapsed periods (including coalesced updates), entry delay and DWT deadline. It is invoked once per serviced IRQ, not once per missed update. Returning false stops the timer. Missed/overrun handling is the application's responsibility; unresolvable counter timing stops the helper with a timebase fault. The helper uses a short interrupt-masked DWT/TIM2/TIM5 snapshot and bounded retry if a timer update crosses the snapshot. Interrupts are restored before the callback. The supported maximum period reserves a small guard below the half-wrap limit; the DWT elapsed calculation requires service within half a counter wrap; if TIM5 was initialized before start, it also guards against excessive elapsed time (within its own wrap). Both counters share the oscillator. Counters wrap at 32 bits. Actual voltage, timing and worst-case interrupt margin require physical qualification.

Startup provides weak named interrupt handlers. Supply a strong handler for a peripheral you own, and do not redefine an IRQ used by an SDK driver you link. Startup initially masks interrupts; explicitly enable them when ready.

## Minimal example
```c
#include "papaya/display.h"

int main(void)
{
    if (papaya_platform_init() == PAPAYA_OK &&
        papaya_display_init() == PAPAYA_OK) {
        papaya_display_fill_rect(20, 20, 200, 200, 0x07E0);
    }
    for (;;) {}
}
```

This illustrates display initialization and drawing; the full [controls example](../examples/controls/main.c) also handles returned status and draws input feedback. See the [real-time example](../examples/realtime/main.c) for scheduled output.

## Persistent presets

The optional **papaya/storage.h** API provides UUID-scoped save, load, list, delete and capacity queries. See [Storage](STORAGE.md) for session ownership, status codes, payload limits, and USB transfer. **papaya_dac_stop()** latches calibrated zero and releases SPI1 after the timer and exclusive DAC writer have stopped.
