# MIDI monitor bench test
Use the SDKMIDI development example on a spare, backed-up device. Disconnect CV output cables; this example does not initialize the DAC. Ensure the MIDI devices use compatible TRS wiring.

1. Install the example through PAPAYA-BOOT. Expect four dark activity squares.
2. Send Note On/Off, CC, clock/start/stop and another supported message (e.g. pitch bend) from a MIDI source. The upper-left, upper-right, lower-left and lower-right squares indicate those respective categories. A persistent red bottom strip indicates UART or queue loss. The example renders activity tiles cooperatively between MIDI/encoder polls; verify fast consecutive controls and sustained traffic.
3. Connect MIDI OUT to an independent MIDI monitor. Press/release the encoder switch: expect channel 1 note 60 velocity 100, then note off. Press/release FN: expect channel 1 CC1 value 127, then 0.
4. Send running-status sequences with interleaved realtime messages, repeated notes, and sustained CC traffic in both directions. Verify against a MIDI monitor; activity squares alone do not establish message fidelity or timing. The example does not echo received data.
5. Release both buttons and confirm the note-off and CC release were transmitted before restoring the known-good application. Check original presets and calibration behavior.

Record board revision, connected MIDI devices, captured messages, errors and observed indicator behavior.
