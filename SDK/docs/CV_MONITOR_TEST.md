# CV monitor bench test
Use the development example SDKCV on a spare Papaya Mango with a working application update interface. Export existing presets and retain a verified recovery application before testing. Disconnect all output cables; the example does not initialize the DAC or guarantee idle output voltage.

1. Enter PAPAYA-BOOT using the encoder at power-on. Copy the SDKCV application package. Confirm the device restarts to a screen with four horizontal bars, a position marker and two button indicators.
2. Turn the encoder in both directions. The white marker moves cyclically. Press and release the encoder switch and FN independently; their indicators highlight while held.
3. Apply a known CV within the documented input domain to one input at a time, A through D. With a negative test voltage, then 0 V, then a positive test voltage (e.g. -5, 0, +5 V), the corresponding bar should contract, return near the center, then expand. Other bars should remain stable with their own inputs held constant. The bar represents inverted raw ADC codes, not calibrated voltages.
4. Vary all four inputs, use the controls, observe for at least one minute. A red top strip denotes a detected driver fault; photograph the screen and note the sequence. Check repeatability after a cold restart.
5. Restore the known-good application through PAPAYA-BOOT. Confirm the original presets and calibration behavior are unchanged.

Record board revision, package name, success/failure of each step and any unexpected display orientation, colors, encoder direction or bar response. This test qualifies basic UI and acquisition only; absolute voltage accuracy, timing accuracy and analog-output safety are separate tests.
