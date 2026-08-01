# Bald Ball 3DS Engine

An open-source C++ foundation for making **Nintendo 3DS homebrew games**. The project is deliberately split into portable game code and 3DS-specific platform code, so ordinary development and testing can happen on a desktop before deploying to hardware.

> This project targets lawful homebrew. It does not include Nintendo SDK code, keys, copyrighted assets, or tools for bypassing console security.

## Current status

The repository currently provides a small, buildable vertical slice:

- C++20 engine library with an application lifecycle and logging;
- a host fallback for rapid compilation and tests;
- a 3DS main loop boundary (START exits) when compiled with devkitPro/libctru;
- a playable `BaldBaller3D prototype v0.1` example and CTest test target;
- procedural upward platforms, momentum-based rolling, charged jumps, and parallax clouds;
- BMP-based sky, cloud, grass, and ground artwork packaged through RomFS.

The engine is intentionally early-stage. Rendering, audio, scenes, asset tooling, and editor features will continue to grow.

## Build on desktop

This verifies the portable core using CMake 3.20+ and a C++20 compiler:

```powershell
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
./build/Debug/BaldBaller3D.exe # Multi-config generators
```

For single-config generators, the executable is usually `build/BaldBaller3D`.

## Building for a 3DS

Install devkitPro's 3DS toolchain through the official Getting Started instructions: <https://devkitpro.org/wiki/Getting_Started>. On Windows, use the devkitPro graphical installer and make sure 3DS Development is selected. This provides devkitARM, libctru, `smdhtool`, and `3dsxtool`.

`.3dsx` is the current first target because it runs in emulators and the Homebrew Launcher. `.3ds` is a cartridge-image format and is not the normal initial homebrew target. Homebrew developers commonly distribute `.3dsx` for the Homebrew Launcher, or a properly signed homebrew `.cia` for installation on a console they control.

The simplest command is:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build-3ds.ps1
```

The exported emulator file will be copied to `dist/3ds/BaldBaller3D.3dsx`.

After installing devkitPro, open a shell where `DEVKITPRO` and `DEVKITARM` are set, then build:

```powershell
cmake -S . -B build-3ds -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/devkitarm-3ds.cmake -DTHREEDS_BUILD_TESTS=OFF
cmake --build build-3ds
```

The sample package will be generated at `build-3ds/BaldBaller3D.3dsx`. Open that file in a 3DS emulator that supports homebrew `.3dsx` loading.

The current demo is `BaldBaller3D prototype v0.1`, a tiny 2.5D upward-climb rolling ball prototype. The player is a shirtless side-facing person inside a semi-transparent rolling ball.

- Circle Pad or D-Pad: roll left and right while grounded.
- Hold A or B: charge jump. Release A or B: jump.
- START: exit.

The controller has no forward/back movement axis. The ball is locked to one side-view lane, so it cannot fall toward or away from the camera. Air control is intentionally disabled; jumps preserve the speed you had at takeoff. Platforms recycle upward procedurally, the camera only follows upward, and falling below the bottom of the screen restarts the run.

The demo packages `resources/Sky.bmp`, `resources/Cloud.bmp`, `resources/Grass.bmp`, and `resources/Ground.bmp` into the `.3dsx` RomFS. These BMPs are sampled at runtime for the sky, parallax cloud layers, grass platform tops, and ground platform sides.

## Layout

```
include/three_ds_engine/  Public engine API
src/core/                 Portable implementation
src/platform/             Platform lifecycle boundary
examples/                 Small playable/sample projects
tests/                    Fast host-side checks
```

## Contributing

Keep game-facing APIs portable. Put console-only headers and calls behind `src/platform` or a narrow renderer/input interface. Add a host test whenever a feature can be tested without a console.

## License

This project is released under the MIT License. See [LICENSE](LICENSE).
