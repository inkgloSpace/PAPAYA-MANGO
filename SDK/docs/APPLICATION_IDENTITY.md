# Application identity

Each application package declares a 32-bit application ID, application name, version, and hardware revision. The ID is intended to remain stable across versions of the same application. The version identifies an application's release, independently of the SDK version and filename.

## Application ID ranges

| ID | Use |
|---|---|
| `0x00000000–0x6FFFFFFF` | Reserved by the platform; unavailable to SDK applications |
| `0x70000000–0x7FFFFFFF` | Registered third-party applications |
| `0x80000000` | Reserved |
| `0x80000001–0x80000009` | SDK examples and validation |
| `0x8000000A–0xFFFFFFFE` | Experimental application development |
| `0xFFFFFFFF` | Reserved |

Choose an unused experimental ID within a local development workspace. Keep it consistent while developing the same project. Experimental IDs are not globally assigned and may collide between developers.

## Register an application

For public distribution, request an ID by opening a [GitHub issue](https://github.com/inkgloSpace/PAPAYA-MANGO/issues/new) with your proposed application name and public publisher identity. Applications may be free or commercial, open or closed source. Approved assignments appear in the [application registry](../tools/application_registry.json). The registry is initially empty; the maintainer must approve additions. Do not select an ID from the registered range yourself.

An assigned ID, name and publisher are retained across releases. Update the version for each application release; retired IDs and names remain reserved. Renaming or transferring an application requires a separate maintainer review and is not supported by automatic allocation.

Build and test a registered application with its assigned ID and name in development mode. When qualified, enable release packaging with the `RELEASE` option of `papaya_application()` or `-DPAPAYA_BUILD_RELEASE=ON` in a generated project. The packager checks the registration and emits release-mode identity metadata. Experimental or retired IDs cannot use this option.

Registration and packaging are not certification or publisher authentication. The registry cannot constrain arbitrary native firmware and does not grant storage allocation rights.

## Inspect an application package

From the SDK directory:

```sh
python3 tools/inspect_package.py path/to/MyApp.papaya
```

The inspector validates the UF2 container, target addresses, block coverage, payload length, CRC and application identity. It prints a JSON report, including a SHA-256 file digest. It never modifies or installs the file. Use `--hardware-revision 1` to require the supplied hardware revision in the manifest. Matching declared metadata is not evidence that the application is electrically compatible.

A missing identity is reported as null for legacy packages. Unknown build information is also reported as null. SDK packaging records static SRAM high-water bytes from verified ELF load/section bounds; this is not a runtime memory-usage measurement. The format checks are not signature verification, source review or certification of executable behavior.

See [platform compatibility](PLATFORM_CONTRACT.md) and [application validation](VALIDATION_AND_RELEASE.md).
