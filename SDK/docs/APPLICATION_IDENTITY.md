# Application identity

A new project receives a random UUIDv4 when generated. The UUID identifies the application across builds and versions; it is stored in the generated CMakeLists.txt and must be retained when distributing an update. No maintainer registration or online service is needed for UUID-based projects. If restoring an existing project, pass its original UUID using `--app-uuid`.

Application identity is independent of the filename, display name, version, board revision and SDK version. Two independently generated projects have different UUIDs even if they have the same display name. Use a different identity for an unrelated fork; retain the UUID only for compatible updates of the same application. A UUID is not authentication or permission to write flash.

## Build and inspect

```sh
python3 tools/new_app.py ../MyApp --name MyApp
```

The UUID is generated once, not on every build. Once qualified, choose release packaging with the `RELEASE` option of `papaya_application()` or `cmake --preset papaya -DPAPAYA_BUILD_RELEASE=ON` in a generated project. Both development and release builds use the same UUID. Inspect the resulting file:

```sh
python3 tools/inspect_package.py path/to/MyApp.papaya --hardware-revision 1
```

The inspector validates the application image bounds, UF2 block coverage, CRCs and identity metadata. It does not establish electrical compatibility, publisher authenticity or runtime safety.

## Legacy compatibility

Existing official apps and older SDK projects retain their numeric IDs and PAID v1 metadata. Numeric ID examples and legacy registration rules remain supported for existing projects; they are not required for a new UUID project. Older bootloaders can validate the unchanged executable-image manifest, but do not report PAID v2 identity or support PMP2 transfer. A bootloader with PMP2 support is required for UUID-aware diagnostics and universal preset transfer; see [Storage](STORAGE.md).

PAID v2 retains the existing 256-byte manifest and first 32-byte executable-image contract. The identity extension version distinguishes UUID metadata from numeric identity. No change to app link address, firmware partition, existing calibration or preset data is required. Never use a truncated UUID as a legacy ID.

See [portable presets](PRESET_FORMAT.md) and [platform compatibility](PLATFORM_CONTRACT.md).
