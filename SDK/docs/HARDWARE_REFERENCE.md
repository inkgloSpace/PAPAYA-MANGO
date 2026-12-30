# Hardware reference
This reference describes the Papaya Mango v1 hardware interface. Verify the supported board revision before targeting physical hardware. See the [reference schematic](https://github.com/inkgloSpace/PAPAYA-MANGO/blob/main/Hardware/Papaya_Mango_Schematic.pdf) for circuit context; it is not a fabrication package.

## MCU and buses

| Resource | Specification |
|---|---|
| MCU | STM32F411CEU6, Cortex-M4F, 512 KiB internal Flash, 128 KiB SRAM |
| Application clock | Crystal profile: 25 MHz HSE, SYSCLK/HCLK 100 MHz, APB1 50 MHz, APB2 and APB1 timer clock 100 MHz; HSI profile: 16 MHz HSI |
| CV output | Four MCP4822 dual 12-bit DACs; eight output jacks; common LDAC |
| CV input | ADC1, four continuous scan channels, DMA2 Stream0 Channel0 |
| Display | ST7789, 240 x 240 pixels, hardware SPI2, RGB565 panel writes |
| Storage | W25Q128, 16 MiB SPI NOR, shares SPI1 with DAC |
| USB | Native full-speed USB (PA11/PA12); the bootloader owns update-mode USB |
| MIDI | TRS Type A wiring, USART1 TX/RX, 31,250 bps; verify both devices use same TRS type |
| Service | SWDIO PA13, SWCLK PA14, NRST; no mass erase |

Bootloader clock setup is not the application clock setup. The SDK configures its own clock and peripheral state. The optional TIM2 helper and TIM5 timekeeping driver reserve their timers only when initialized. Other timers and interrupt vectors are available to applications subject to hardware and driver ownership.

## Pin map and ownership

| Pin | Peripheral / physical function | Ownership |
|---|---|---|
| PA0 | BPM LED / master clock indication | Timing |
| PA1 | Timing probe | Diagnostics |
| PA2 | Timing probe | Diagnostics |
| PA3 | Timing probe | Diagnostics |
| PA4 | CV A, ADC1_IN4 | ADC |
| PA5 | SPI1 SCK, DAC + NOR | SPI1 arbiter |
| PA6 | CV B, ADC1_IN6 | ADC |
| PA7 | SPI1 MOSI, DAC + NOR | SPI1 arbiter |
| PA8 | TFT RESET (schematic OLED_RST) | Display |
| PA9 | USART1 TX, MIDI OUT | MIDI |
| PA10 | USART1 RX, MIDI IN | MIDI |
| PA11 / PA12 | USB D- / D+ | USB |
| PA13 / PA14 | SWDIO / SWCLK | Service, reserved |
| PA15 | Encoder push switch / Boot request | UI / boot |
| PB0 | CV C, ADC1_IN8 | ADC |
| PB1 | CV D, ADC1_IN9 | ADC |
| PB2 | DAC1 CS, outputs 1/2 | SPI1 arbiter |
| PB3 | FN button, active low / LOG request | UI / boot |
| PB4 | SPI1 MISO, NOR DO | SPI1 arbiter |
| PB5 | DAC2 CS, outputs 3/4 | SPI1 arbiter |
| PB6 | DAC3 CS, outputs 5/6 | SPI1 arbiter |
| PB7 | DAC4 CS, outputs 7/8 | SPI1 arbiter |
| PB8 / PB9 | CTRL_SCL / CTRL_SDA header | Reserved; not a supported SDK interface yet |
| PB10 | Inverting LDAC transistor drive | DAC |
| PB12 | TFT backlight, schematic OLED_CS | Display |
| PB13 | SPI2 SCK | Display |
| PB14 | TFT D/C | Display |
| PB15 | SPI2 MOSI | Display |
| PC13 | NOR CS | SPI1 arbiter |
| PC14 / PC15 | Encoder quadrature A/B | UI |

Unlisted pins are not automatically free. Probe pins PA1/2/3 are available for application-specific timing instrumentation within their documented roles. PA11/12 cannot be repurposed for an encoder. The TFT has no exposed chip-select pin; PB12 controls the backlight.

## Signal and initialization rules
- DAC CS active low; all inactive before enabling SPI. SPI1 uses mode 0 for MCP4822 (16-bit command), NOR uses byte transactions. PB10 LOW -> transistor off -> physical LDAC HIGH; PB10 HIGH -> physical LDAC LOW. Load registers, then pulse LDAC once to latch a frame. Use actual calibrated descending codes; zero DAC code is **not** a safe 0 V output. Do not latch partial frames or toggle LDAC while NOR owns the bus.
- Nominal user output ranges are 0..5 V, 0..10 V and -5..+5 V. SDK voltage APIs should use signed integer millivolts with range/status checks, and explicitly request an output mode. Distinguish commanded voltage from measured analog voltage. Only a validated calibrated transfer can promise voltage accuracy.
- ADC inputs are analog-inverting: positive CV lowers ADC code. Nominal input domain is -10..+10 V, 12-bit conversion; A/B/C/D scan order is fixed. Filtered data and raw edge detection have distinct latency and semantics. Do not assume ADC raw 2048 is exactly 0 V; apply per-unit calibration.
- LCD: SPI2 mode 3 for this hardware reference. Initialize backlight, reset, orientation/color order and controller explicitly. Avoid a full RGB565 framebuffer (115,200 B) by choosing tiles or an indexed buffer; account for DMA ownership and partial updates.
- Encoder/FN debouncing and event capture are foreground/nonblocking; document click/hold semantics in each app. Boot gestures remain unchanged.
- MIDI byte queues must be bounded; malformed/running-status/realtime interleaving and queue saturation must be tested. MIDI CC is 7-bit and transport has finite bit rate; a MIDI path does not provide 12-bit CV resolution.
- Hardware safe state is a required bench test, not an inferred guarantee from software. The minimal startup example does not control the DAC or display. Before the first active driver test, disconnect output cables and measure startup/stop/reset transients and actual idle voltages.
