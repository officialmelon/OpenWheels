# Xbox 360 port status (XSDK / Xenos)

OpenWheels now has a dedicated Xbox 360 CMake project with a real game
executable target and a separate diagnostic probe. The game target is wired
to the Cocos2d-x engine, the full platform-neutral game/editor source set,
the Xenos renderer and Xbox platform adapters. This is an active port in
development, **not yet a verified playable game**.

## Current build validation

Status recorded December 10, 2026. See the
[latest Xbox workflow](https://github.com/radmanplays/OpenWheels/actions/workflows/xbox360-bootstrap.yml)
for the current result.

| Area | Verified status |
|---|---|
| XSDK PowerPC C/C++ toolchain | Built and compiler-checked in preceding CI |
| XSDK runtime and shader compiler | Built in preceding CI |
| XSDK-compatible glslang | Built in preceding CI |
| Cocos2d-x 3.17.2 fetch and Xbox patch | Passed in preceding CI |
| Xbox CMake configuration | Passed in preceding CI |
| Full game Ninja build | Not yet passed |
| Cocos `cocos2d` static library link | Not yet confirmed by a completed build |
| `OpenWheelsXboxGame` link and `OpenWheelsXboxGame.xex` | Not yet verified |
| `OpenWheelsXboxProbe.xex` on the latest head | Not yet verified |
| Emulator boot | No confirmed test |
| Real Xbox 360 hardware | No confirmed test |

The full build on commit `ad686bb2229a9a2481a7a758090fed93b8a219ad`
reached 894/990 Ninja steps. The Xenos renderer, Xbox audio/input/network
sources, online UI and the vendored Blowfish sources compiled. The build then
stopped at `src/online/Protocol.cpp` because its `#include <zlib.h>` did
not receive the zlib target's include directories. Commit
`0ace5f3d3f1b32d021fff5b7473874c6c97e5d0f` adds the XSDK-built
`zlibstatic` target to both the GameCore compile usage requirements and the
game executable link. Xbox workflow run
[48419189864](https://github.com/radmanplays/OpenWheels/actions/runs/48419189864)
was started to validate that fix; it was still installing build dependencies
at the last recorded check. Standard CI unit tests passed on that head, while
the headless smoke test was still running.

A successful CMake configure or a successfully compiled diagnostic probe is
not proof that the Cocos library and actual game executable link. The
workflow's final build step must produce **both** non-empty XEX files and
prints each file's size and SHA-256 checksum. Only then should those outputs
be described as built.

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
The patched Cocos CMake project defines the `cocos2d` library target; its
successful archive link remains subject to full-build verification.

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
- The Xbox GLView does not yet provide a software keyboard/IME or desktop
  clipboard paste. Online UI text entry is therefore incomplete.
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
launch unsigned code. When the game XEX is actually produced, validate the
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
