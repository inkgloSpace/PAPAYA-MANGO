# Platform compatibility
Papaya Mango applications are native firmware images for the STM32F411CEU6. The SDK targets the existing Papaya Mango USB application update interface, using the `.papaya` package format.

## Application memory budget

| Resource | Address range (inclusive) | Capacity |
|---|---|---|
| Reserved bootloader | 0x08000000–0x0800FFFF | 64 KiB |
| Application payload | 0x08010000–0x0805FEFF | 327,424 bytes |
| Reserved application manifest | 0x0805FF00–0x0805FFFF | 256 bytes |
| Protected internal storage | 0x08060000–0x0807FFFF | 128 KiB |
| SRAM | 0x20000000–0x2001FFFF | 128 KiB |

The application payload includes the vector table, code, constant data and initialized-data load image. The SDK linker and ELF packager require at least 4 KiB below the initial stack pointer, including .noinit and custom allocated RAM sections. The inspector reports static RAM high-water bytes (including placement gaps); it does not predict stack depth or dynamic allocations. Reserve additional SRAM for actual interrupt nesting, stack, DMA buffers and any dynamic allocation. The external 16 MiB NOR flash is persistent data storage, not additional executable internal flash.

The startup code must establish its own clocks, peripheral state, interrupt configuration and runtime initialization. Do not assume the bootloader's peripheral settings are available to your application. Link at 0x08010000 using the SDK linker configuration; let the packaging tool create the application manifest. Do not modify the bootloader or protected storage.

## Application packaging
The `.papaya` container carries an application image, integrity information and application identity metadata. Use the supported packager rather than editing the package manually or copying an arbitrary raw binary. Application names, versions and IDs are separate from SDK versioning. See [application identity](APPLICATION_IDENTITY.md) for UUID generation and package inspection. New UUID projects do not require registration; legacy numeric projects retain their original identity rules. Hardware compatibility should be declared for each release. The packager checks ELF load segments, allocated sections, entry point and payload correspondence against the application region; packaging cannot establish the safety of native code at runtime.

Integrity checking detects accidental corruption; it does not establish publisher authenticity. Applications execute natively with hardware access and are not sandboxed.

## Persistent data
The device contains shared persistent storage used by applications and system services. Preserve existing data and device calibration. The calibration service may read existing device calibration at application startup, before DAC initialization. General-purpose external flash writes and raw erase operations are not part of the SDK API. Do not treat unallocated-looking addresses as free space. Bootloader, official preset partitions, calibration, system data, logs and import/export staging are reserved. An application ID does not authorize storage allocation.

The optional [Storage API](STORAGE.md) allocates shared preset capacity dynamically by UUID. It does not grant raw access to external flash. Use only the API for presets, with transport stopped and SPI1 released.

## Recovery
For a working update interface, reinstall a known-good compatible `.papaya` application through PAPAYA-BOOT. Bootloader repair and direct flash programming are separate service operations. Never mass-erase the device.

See [getting started](DEVELOPER_GUIDE.md) for the normal application installation workflow and [hardware reference](HARDWARE_REFERENCE.md) for the board resources. The included packager builds application containers from the SDK itself. Compatibility qualification on physical devices is still in progress.
