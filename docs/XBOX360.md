# Xbox 360 port status (XSDK / Xenos)

OpenWheels now has a dedicated Xbox 360 CMake project with a real game
executable target and a separate diagnostic probe. The game target is wired
to the Cocos2d-x engine, the full platform-neutral game/editor source set,
the Xenos renderer and Xbox platform adapters. This is an active port in
development, **not yet a verified playable game**.

## Current build validation

Status verified December 10, 2026. The latest completed Xbox workflow is
[run 48587869383](https://github.com/radmanplays/OpenWheels/actions/runs/48587869383),
built from PR head
`2863c42daeeec71385e9e76f343f903bc0685652`.

| Area | Verified status |
|---|---|
| XSDK PowerPC C/C++ toolchain | Compiler-checked; cached toolchain restored |
| XSDK runtime and shader compiler | Built successfully |
| XSDK-compatible glslang | Built successfully |
| Cocos2d-x 3.17.2 fetch and Xbox patch | Passed |
| Xbox CMake configuration | Passed |
| Cocos `cocos2d` static library | Compiled and linked |
| `OpenWheelsXboxGame` | Compiled and linked |
| `OpenWheelsXboxProbe` | Compiled and linked |
| Game XEX | Produced; 13,553,664 bytes |
| Probe XEX | Produced; 958,464 bytes |
| Standard CI unit tests | Passed |
| Standard CI headless build and smoke tests | Passed |
| Emulator boot / gameplay | Not tested |
| Real Xbox 360 hardware | Not tested |

The Xbox workflow verified both XEX outputs were non-empty and recorded these
SHA-256 hashes:

- Game: `d2943635cf75f607a0a807f247935184a319ffd44031be72f91d5214f8fc4df2`
- Probe: `10952119c49f279b4a9e059e818357b0098650af48b80777d8fdc0248d97a1fe`

Both files were uploaded in the
[openwheels-xbox360-xex artifact](https://github.com/radmanplays/OpenWheels/actions/runs/48587869383/artifacts/16425039068).
I downloaded and extracted the ZIP, confirmed it contains exactly those two
non-empty XEX files, independently reproduced both SHA-256 hashes, and used
the system `file` utility to identify each as a Microsoft Xbox 360 executable.
This verifies the produced build artifacts and their container format; it does
not establish that the game boots or renders correctly on a console.

The same head's [standard CI run](https://github.com/radmanplays/OpenWheels/actions/runs/48587869380)
passed both jobs: unit tests and the headless game build/smoke tests. The Xbox
build log also reports that Xenia's static instruction scan skips 144
instructions and that analysis through those functions is unreliable. This
is a scan warning, not an emulator boot result. Neither Xenia nor
real-hardware gameplay has been confirmed.

## Targets and outputs

The Xbox project is kept separate from the desktop/mobile root build.

| CMake target | Purpose | XEX title ID |
|---|---|---|
| `OpenWheelsXboxGame` | Actual OpenWheels game executable; links Cocos, GameCore, Xenos renderer, Box2D, FAudio, Blowfish and zlib | `0x4F57474D` |
| `OpenWheelsXboxProbe` | Separate low-level diagnostic executable | `0x4F575850` |

Expected output paths after a successful build:

```text
build/xbox360/OpenWheelsXboxGame.xex
build/xbox360/OpenWheelsXboxProbe.xex
```

The Cocos2d-x 3.17.2 source is fetched by the Xbox workflow and patched by
`tools/patch_cocos_xbox360.py`. The patch selects console-compatible Cocos
platform and module sources, avoids desktop GLFW/OpenGL dependencies, and
connects supported Cocos triangle/texture batches to the Xenos renderer.
The patched Cocos CMake project defines the `cocos2d` library target; its static archive and the final game executable both linked successfully in the workflow above.

## Implemented platform integration

- **Xenos rendering:** solid and textured triangle lists, indexed batches,
  RGBA texture uploads, UV sampling, MVP constants, common Cocos blend
  factors, scissor mapping, and fence-protected GPU upload buffers.
- **Cocos runtime:** Xbox game entry point, Cocos `AppDelegate`/Director
  startup, XSDK-backed GLView frame lifecycle, renderer bridge and
  Xbox-specific FileUtils implementation.
- **Game drawing:** Xbox geometry paths for `FFDrawNode`, terrain and
  Box2D debug drawing.
- **Audio:** FAudio-Xenon with SDL3-Xenon output and OGG Vorbis decoding for
  mono/stereo tracks. The staging tool converts MP3 files to OGG because the
  Xenon FAudio build does not provide an MP3 decoder.
- **Storage:** XAM saved-game package adapter, writable
  `save:/OpenWheels/` path and FileUtils/UserDefault integration.
- **Controllers:** XAM polling for four controller ports, analog axes,
  triggers, buttons and rumble.
- **Networking:** existing TCP channels, LAN discovery and online level
  transfer remain included. XSDK's socket wrapper maps Winsock errors to
  `errno`; Xbox sends use the supported zero-flags path.
- **Online protocol:** Xbox builds a small Blowfish subset from OpenSSL
  1.1.1w source for the existing Blowfish-CBC level protocol. The normal
  desktop build continues using its existing OpenSSL dependency.

These are source/build integration statements, not hardware-test claims.

## Known runtime and feature gaps

- Xenos render-target/FBO support is not implemented. Cocos
  `RenderTexture`, blood blur and other offscreen post-processing are not
  supported; the optional blood blur/GL post-processing paths are disabled
  on Xbox.
- Arbitrary custom OpenGL commands and all game-specific shader/texture
  formats have not been inventoried or ported. Compatibility-shim no-ops
  must not be interpreted as rendering support.
- Cocos IME and EditBox text entry use the XAM on-screen keyboard. Desktop
  clipboard paste is unavailable. Closing an edit control suppresses its late
  callback, but the current XSDK wrapper does not expose a way to dismiss an
  already-open XAM keyboard programmatically.
- Cocos HTTP/HTTPS requests fail explicitly because an HTTP/TLS transport is
  not implemented. TCP/LAN peer networking is compiled, but HTTP-backed online
  services such as account and online-level APIs are unavailable.
- `Application::openURL()` has no Xbox browser implementation.
- The audio, storage, network and controller adapters have not been
  validated for latency, persistence, reconnect behavior or sustained use
  on hardware.
- No proprietary game assets are committed. The game asset bundle must be
  supplied by the user and staged beside the executable.

Stage assets (including MP3-to-OGG conversion) with:

```sh
python3 tools/prepare_xbox_assets.py \
  --source /path/to/your/assets \
  --destination build/xbox360/assets
```

## Build

The GitHub Actions workflow checks out XSDK, SDL3-Xenon, FAudio-Xenon and
glslang-Xenon; builds or restores the PowerPC toolchain; builds the XSDK
runtime and shader compiler; fetches and patches Cocos; configures this
CMake project with the XSDK toolchain; then builds and verifies the game and
probe targets.

For a local build, first install/build XSDK, its PowerPC toolchain and the
XSDK-compatible GLSL compiler. From the repository root:

```sh
export XSDK_SDK="$HOME/xsdk"
export XSDK_TOOLCHAIN="$HOME/xsdk-gcc"

cmake -S xbox360 -B build/xbox360 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$XSDK_SDK/cmake/xsdk.cmake" \
  -DXSDK_TOOLCHAIN="$XSDK_TOOLCHAIN" \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build/xbox360 --target OpenWheelsXboxGame OpenWheelsXboxProbe
```

The Xbox targets must use PowerPC/XSDK-built dependencies. The desktop
prebuilt libraries under the normal Cocos dependency bundle are not valid
Xbox link inputs.

## Console testing

These unsigned homebrew XEX files require a console/environment that can
launch unsigned code. The current CI outputs are build artifacts only; validate the
main menu, controller navigation, character selection, campaign levels,
terrain/physics, effects, audio, editor, save persistence, networking,
shutdown and memory/GPU stability separately from the diagnostic probe.
Record emulator results separately from real-console results. Neither kind
of runtime test has been confirmed for the current branch.

Useful references:

- [XSDK getting started](https://github.com/xenosworks/xsdk/blob/main/docs/GETTING_STARTED.md)
- [XSDK CMake toolchain](https://github.com/xenosworks/xsdk/blob/main/cmake/xsdk.cmake)
- [XSDK GPU API](https://github.com/xenosworks/xsdk/blob/main/include/xsdk/gpu.h)
- [XSDK pitfalls](https://github.com/xenosworks/xsdk/blob/main/docs/PITFALLS.md)
- [Xbox CMake project](../xbox360/CMakeLists.txt)
- [Cocos patch script](../tools/patch_cocos_xbox360.py)
- [Xbox asset staging tool](../tools/prepare_xbox_assets.py)
