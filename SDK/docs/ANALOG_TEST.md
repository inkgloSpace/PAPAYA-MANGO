# Analog bench test
The SDKAnalog development example is intended for a spare, backed-up module. Disconnect all patch cables from its output jacks. Use measuring instruments to verify voltages before connecting other modules. A stored calibration record and a successful command are not proof of actual physical output.

1. Install the example through PAPAYA-BOOT. The display shows eight output calibration indicators (two rows of four, CH1–CH8) and four input indicators (A–D). Green output/cyan input means validated data; red means unavailable.
2. With all eight output indicators valid, press and release the encoder button to request a calibrated 0 V frame. Measure all eight output jacks with a high-impedance voltmeter or oscilloscope. The bottom indicator turns green if the driver accepted the frame.
3. Hold FN to command CH1 to +1 V; release to command 0 V. Other outputs should remain at 0 V. The bottom indicator is yellow while +1 V is commanded. Record measured values and startup/release transients.
4. A red top strip indicates a driver/calibration fault. A failed SPI transaction cannot guarantee zero voltage; disconnect outputs if still connected and restore a known-good application. Never attempt calibration modification or raw flash erasure.
5. Return all outputs to commanded zero and restore the original application through PAPAYA-BOOT. Check original presets and device calibration behavior.

This is an initial electrical test, not full voltage-range/pitch/timing qualification. Later tests must measure all channels across supported ranges, load conditions, failure paths and update timing.
