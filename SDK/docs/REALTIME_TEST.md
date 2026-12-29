# Real-time output bench test

Use a dedicated development unit, backed-up presets and a known-good recovery application. Keep output cables disconnected until initial measurements with a high-impedance oscilloscope are safe.

## SDKRealtime
1. Build and verify the package. Install using the application update drive.
2. Before arming, verify the display and controls. The gray block indicates stopped; it does not guarantee analog zero before DAC initialization.
3. Press the encoder. The block turns green. Measure CH1: nominal 2 Hz, alternating calibrated 0 V and 1 V with 250 ms high and low intervals. Other seven outputs are commanded zero.
4. Press FN. The block turns gray; all outputs should return to calibrated zero. A red top bar indicates a fault; confirm actual output voltage.
5. Restore the known-good application and verify preset and calibration retention.

## Timing qualification

- Probe SPI1 and LDAC to measure 100 µs frame cadence at the example-selected 10 kHz, eight words per latch and chip-select/LDAC timing. Verify the full 12-bit converter transfer.
- Compare pulse frequency and accumulated phase to an independent reference; distinguish oscillator tolerance from scheduling error.
- Observe scheduler statistics in a debugger or a foreground telemetry view. Under representative worst-case display, MIDI and CV activity, verify no missed periods, overruns or transfer faults; measure actual worst-case IRQ duration and margin rather than relying on mean load or model cycle counts.
- Exercise stop/restart, clock start failure, timer wrap, delayed IRQ and SPI transfer failure on a test build. Confirm fault reporting, no catch-up burst, no incomplete latch and explicit zero recovery. The fault path does not guarantee zero until successful DAC recovery.
- Record hardware revision, duration, load, counters and measured timing deviations.

The model tests validate control flow and register configuration, not real hardware timing or voltage. These measurements are required before distributing a real-time application.
