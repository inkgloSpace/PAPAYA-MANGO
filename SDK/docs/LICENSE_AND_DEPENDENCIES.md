# License

The distributed Papaya Mango SDK source and examples are available under the [MIT License](../LICENSE). You may use and modify the SDK to create and distribute free or commercial applications, including closed-source applications. Preserve the required copyright and permission notices when distributing the SDK or substantial portions of it.

The SDK license does not apply to separate official applications, the bootloader, artwork, hardware trademarks or other material not distributed as part of the SDK. Application registration is separate from licensing and is not an endorsement.

## Development dependencies

The SDK does not bundle the compiler, build tools or instruction emulator. The developer obtains Arm GNU Toolchain, CMake, a build generator and Python separately. Optional host validation uses a native C compiler and Unicorn.

Application builds use the GNU Arm compiler runtime (`libgcc`). Check the applicable runtime license and exception included with your toolchain when distributing an application. Any third-party libraries or assets added to an application retain their own terms.
