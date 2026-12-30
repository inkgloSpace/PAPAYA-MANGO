# Papaya Mango

**One hardware platform. Multiple musical identities.**

Papaya Mango is a reconfigurable digital Eurorack module designed for a wide range of audio and control voltage applications, including sound synthesis, modulation, sequencing, and musical experimentation.

Built around an STM32 microcontroller, Papaya Mango features eight programmable output channels, four bipolar CV inputs, and MIDI input and output, providing a flexible hardware foundation for various musical applications.

Rather than being limited to a fixed set of functions, Papaya Mango derives its functionality from interchangeable firmware applications (apps). Each app implements its own signal processing algorithms, channel behavior, user interface, and musical workflow, allowing the same hardware to function as different types of Eurorack modules.

## Hardware Overview

- 8 independently programmable output channels
- 4 bipolar CV input channels
- MIDI input and output
- STM32-based processing architecture
- Full-color graphical display
- Rotary encoder and function button interface
- Eurorack-compatible form factor

## Papaya 101

Practice importing presets, updating firmware and changing apps on a virtual Papaya Mango. Drag sample files from a simulated Mac desktop to the PAPAYA-BOOT drive and follow the module display.

**[Launch Papaya 101](https://inkglospace.github.io/PAPAYA-MANGO/Papaya%20101/index.html)** · [Read the USB guide](Papaya%20101/README.md)

## Firmware Applications

### Hot to Go

Hot to Go is a multi-channel modulation, clock generation, and sequencing app for Papaya Mango. It provides eight independently configurable channels with a range of signal generation and processing capabilities.

**[Launch Hot to Go Simulator](https://inkglospace.github.io/PAPAYA-MANGO/Hot%20To%20Go/Papaya_Mango_Simulator_HTG.html)**

Key features include:

- Master clock with per-channel multiplication and division
- Waveform and modulation generators
- ADSR envelope generation
- Euclidean rhythm generation
- Step sequencing
- Cross-channel modulation (X-MOD)
- External CV modulation
- MIDI integration
- Real-time waveform visualization (MINISCOPE)
- Preset storage and recall

## Papaya Mango SDK

Build your own native applications in C or C++ for Papaya Mango. The SDK provides direct hardware access, optional peripheral drivers, example applications, and tools to build and package firmware as `.papaya` files for installation over USB.

**[Explore the SDK](SDK/README.md)** · [Getting started](SDK/docs/DEVELOPER_GUIDE.md) · [Hardware reference](SDK/docs/HARDWARE_REFERENCE.md)

SDK 0.2.0 adds automatically generated application identities and persistent presets with USB import/export. See the [preset storage guide](SDK/docs/STORAGE.md) for the API, file format and bootloader compatibility.

The SDK is available under the [MIT License](SDK/LICENSE), including for commercial and closed-source applications.

## Hardware documentation

[Reference schematic (PDF)](Hardware/Papaya_Mango_Schematic.pdf)

## About This Repository

This repository serves as the central software hub for Papaya Mango and is intended to host:

- **Firmware Apps** — Embedded applications developed for the Papaya Mango hardware.
- **Software Simulators** — Interactive software implementations for exploring individual apps without requiring physical hardware.
- **SDK** — Tools, drivers and examples for building independent applications.
- **Documentation** — Technical references, application specifications, and user guides.
