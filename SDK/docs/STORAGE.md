# Persistent presets

A UUID-based application owns an independent namespace. Use the application's persistent UUID from its generated project; keep that identity unchanged across versions. The SDK allocates external flash automatically. No registration or developer-selected address is needed.

## Save and load

Include **papaya/storage.h**. Serialize your state into a portable byte buffer (explicit field sizes and byte order rather than compiler-dependent structs). Each preset includes a 32-bit logical key (0 to 0xFFFFFFFE), a nonzero schema version and a label of up to 23 ASCII letters, digits, spaces, underscores, hyphens or dots. The payload is 1–16,384 bytes. Your application defines the schema and validates loaded data before using it.

Storage operations are synchronous and intended for stopped transport. Stop real-time timers and release any real-time DAC writer first. If you initialized the DAC, call **papaya_dac_stop()** to latch calibrated zero and release SPI1; check every return value. Never call storage or DAC shutdown from an interrupt. Stop any custom writers too. Close storage before reinitializing the DAC with the same ranges and restarting your engine. The SDK does not impose a sample rate.

~~~c
#include "papaya/storage.h"

uint8_t state[] = { 42, 7 }; /* app-defined schema */
papaya_storage_status_t status = papaya_storage_open();
if (status == PAPAYA_STORAGE_OK) {
    status = papaya_storage_save(0, 1, "My preset", state, sizeof state);
    papaya_storage_close();
}
~~~

Call **papaya_storage_info(key, &info)** for length and schema, then **papaya_storage_load(key, buffer, capacity, &info)**. The SDK checks payload integrity; discard the destination on any error. Use **papaya_storage_list(ordinal, &info)** with increasing ordinals until NOT_FOUND (sorted by key), **papaya_storage_delete(key)** to explicitly free a record, and **papaya_storage_space(&free, &largest)** for global free and largest contiguous extent in 4096-byte sectors. A failed mutation may require closing and reopening storage before retrying. Unknown or corrupt metadata is never automatically formatted.

## Capacity and transfer

The initial shared data pool contains 223 data sectors (892 KiB before per-record headers and alignment). Every record has a 256-byte header and uses one or more whole sectors. Transactional replacement needs a separate free extent, so FULL can occur even if the old record has the same size. Fragmentation may also reduce the largest available extent. Other apps' records are never evicted automatically. Storage adds approximately 6.3 KB of RAM only to applications that link the optional API; there is no background storage scheduler.

USB import/export requires a bootloader with PMP2 support. Existing units may require a bootloader service update; contact InkgloSpace for the supported update procedure. A .papaya application update does not replace the bootloader. Presets are not bound to a unit serial number, and can be transferred between units with the same application UUID and compatible hardware.

With a compatible bootloader:

- Power on holding FN to enter PAPAYA-LOG and copy the active UUID application's files from PRESETS. The full label and key appear in the filename; .pmp contains the UUID, key, hardware revision, schema, label and opaque payload.
- Install the same application (same UUID) on the destination. Power on holding the encoder to enter PAPAYA-BOOT, then drag up to 16 .pmp files to the drive. Hold the encoder to confirm import, or press FN to cancel before confirmation. Records keep their logical keys; a matching key replaces its previous preset. A batch commits one record at a time; if the pool fills or power is lost, some complete records may already have been saved. The display reports the completed count.
- The extension is .pmp for both legacy and UUID preset formats; content identifies the format. Renaming a file does not change its owner or key. The same app may import older schema versions, but only its developer can define a migration.

The SDKStorage example uses a dedicated demo UUID and key 0. Turn to change the value, click to save, and press FN to load. It makes no writes on startup. Generate a fresh application UUID when building your own application; do not reuse the demo identity.

The format is detailed in [Preset format](PRESET_FORMAT.md). UUID and CRC are namespace and integrity mechanisms, not security isolation for arbitrary native firmware.
