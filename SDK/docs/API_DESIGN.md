# API design

The [API reference](API_REFERENCE.md) documents the implemented functions. Use the drivers independently, or implement your own peripheral and timing architecture.

## Programming model

An app is a native, standalone Cortex-M4 firmware image. The application links its own static SDK library at build time. There is no operating system, mandatory processing loop or runtime isolation. Unused driver functions can be removed by the linker.

| Module | Responsibility | Execution ownership |
|---|---|---|
| platform | Clocks, initialization and status | Startup / foreground |
| time | Free-running hardware timebase | Foreground / documented time readers |
| timer | Optional periodic callback and deadline statistics | Timer ISR + foreground snapshots |
| dac | Calibrated voltage conversion, raw codes and atomic eight-channel frames | DAC owner |
| cv | Coherent four-input acquisition | ADC DMA + reader |
| display | Fill, outline, line, text, bitmaps and cooperative slices | Foreground |
| controls | Encoder and button polling | Foreground |
| midi | Timestamped RX, typed messages and bounded TX | USART ISR + foreground |
| calibration | Read and validate unit calibration | Startup, read-only |
| storage | UUID-owned records and shared preset capacity | Foreground, stopped transport |

The developer owns musical timing, transport, synchronization, synthesis, modulation and application state. [Storage](STORAGE.md) is optional and requires exclusive SPI1 ownership.

## Data conventions

- DAC channels use indices 0–7 for CH1–CH8; CV inputs use 0–3 for A–D.
- Voltage is signed integer millivolts. Raw 12-bit converter codes use 0–4095. Calibrated voltage and raw code APIs are distinct.
- Time uses explicit microseconds or core cycles. Follow the documented counter wrap and atomicity rules.
- MIDI channels use 0–15 and wire data values 0–127.
- Check status returns and driver health. Use caller-owned buffers and bounded work in real-time code.

## Application lifecycle

1. Initialize the platform.
2. Load and validate device calibration before using calibrated outputs.
3. Initialize the peripherals your application needs. Confirm safe voltages before connecting other modules.
4. Choose a timer, cadence and interrupt priority; publish parameter changes at safe frame boundaries.
5. Service controls, display and communication in foreground code.
6. On stop or fault, explicitly stop output scheduling, request safe output voltages and terminate active MIDI notes. A failed bus transaction cannot guarantee analog zero.

The freestanding C++17 runtime supports static initialization and bounded destructor registration. See [Getting started](DEVELOPER_GUIDE.md) for the build and runtime options.

## Versioning

SDK, application and hardware compatibility versions are independent. The SDK follows semantic versioning; its 0.x source API may change. Installed applications are standalone images and do not dynamically depend on later SDK releases. Use the established .papaya update format and [application identity](APPLICATION_IDENTITY.md). New applications receive a UUID automatically; existing numeric identities retain their legacy compatibility.
