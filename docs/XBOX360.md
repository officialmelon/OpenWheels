# Xbox 360 port status (XSDK / Xenos)

OpenWheels now has a dedicated Xbox 360 CMake project with a real game
executable target and a separate diagnostic probe. The game target is wired
to the Cocos2d-x engine, the full platform-neutral game/editor source set,
the Xenos renderer and Xbox platform adapters. This is an active port in
development, **not yet a verified playable game**.

## Current build validation

Status reviewed December 11, 2026. The latest completed Xbox build is
[run 48737483590](https://github.com/radmanplays/OpenWheels/actions/runs/48737483590),
built from PR head
`964d5c296c60ebd880411b4106cb48e4edd1b784`. It compiled and linked the
game and diagnostic-probe XEX targets, including the XSDK libcurl/Mbed TLS
integration and constrained Xenos colour-render-target implementation.
The PowerPC toolchain was restored from the workflow cache on this run.

| Area | Current revision status |
|---|---|
| XSDK PowerPC C/C++ toolchain | Passed |
| XSDK runtime and shader compiler | Built successfully |
| XSDK-compatible glslang | Built successfully |
| Cocos2d-x 3.17.2 fetch and Xbox patch | Passed |
| Xbox CMake configuration | Passed |
| Cocos static library | Compiled and linked |
| `OpenWheelsXboxGame` | Compiled and linked; XEX produced |
| `OpenWheelsXboxProbe` | Compiled and linked; XEX produced |
| HTTP/TLS dependency configuration and link | Passed |
| CA bundle staging | Included in workflow artifact |
| Standard CI unit tests | Passed |
| Standard CI headless build and smoke tests | Passed |
| Xenos colour RenderTexture code compile/link | Passed |
| Xenos render-target probe compiled and packaged | Passed; target registration/draw/resolve still need runtime execution |
| Actual HTTPS request on Xenia/hardware | Not tested |
| Emulator boot / gameplay | Not tested |
| Real Xbox 360 hardware | Not tested |

The workflow produced these current-revision outputs:

| Output | Size | SHA-256 |
|---|---:|---|
| `OpenWheelsXboxGame.xex` | 14,974,976 bytes | `16abd088d63f8c3437faf11c41a00930c8d58844713d1b18b9b919c7f72252ef` |
| `OpenWheelsXboxProbe.xex` | 962,560 bytes | `ea19f3ce2e7ff8fe7fd55a8268cbd7093df293035cc566e65d2dcf8ba0d82db7` |

[Download current-revision Xbox XEX and CA bundle artifact](https://github.com/radmanplays/OpenWheels/actions/runs/48737483590/artifacts/16498581090).
The build log confirms both targets were compiled, linked, and checked as
non-empty XEX files. The GitHub Actions artifact ZIP digest is
`c4fa75396b536881e3629cef96b4a3b532330df2ba951b56fb3bdedde53dcf7d`.
The corresponding [standard CI run 48737483610](https://github.com/radmanplays/OpenWheels/actions/runs/48737483610)
passed unit tests and headless build/smoke tests. The workflow's Xenia
static instruction scan warns that 156 instructions are skipped, so this
is not an emulator boot result. These outputs establish cross-build and
packaging success, not playable runtime behaviour.

The earlier baseline artifacts below are retained as historical build evidence;
they predate the current Xenos RenderTexture implementation and are not the current binaries.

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

The historical baseline Xbox workflow verified both XEX outputs were non-empty and recorded these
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

The prior baseline's [standard CI run](https://github.com/radmanplays/OpenWheels/actions/runs/48593447931)
passed unit tests and headless game build/smoke tests. The Xbox build log also
reports that Xenia's static instruction scan skips 144 instructions and that
analysis through those functions is unreliable. This is a scan warning, not
an emulator boot result. Neither Xenia nor real-hardware gameplay has been
confirmed.

## Current revision status

The latest source includes pinned Mbed TLS 3.6.7 and XSDK libcurl dependencies,
a Cocos HTTP-only network source selection, a staged CA bundle, and explicit
peer/hostname verification. The current PR-head XSDK workflow compiled and
linked this integration and packaged both XEX outputs. This remains cross-build
evidence only: successful HTTPS requests and online account/level flows have
not yet been exercised in Xenia or on hardware.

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
static archive and the final game executable linked successfully in the
current workflow above.

## Implemented platform integration

- **Xenos rendering:** solid and textured triangle lists, indexed batches,
  RGBA texture uploads, UV sampling, MVP constants, common Cocos blend
  factors, scissor mapping, fence-protected GPU upload buffers, and a
  constrained colour-only eDRAM render-target path.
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
- **HTTP/HTTPS source integration:** Cocos HTTP and download sources use the
  pinned XSDK libcurl port with Mbed TLS. Peer and hostname verification are
  enabled, and the XSDK CA bundle is staged as
  `build/xbox360/assets/cacert.pem`. The dependencies and HTTP/TLS source
  integration compile and link in the current XEX build. WebSocket and
  Socket.IO are excluded from the Xbox Cocos network target; the separate
  TCP/LAN implementation remains available. Successful HTTPS requests and
  online account/level flows still need runtime verification.

These are source/build integration statements, not hardware-test claims.

## Known runtime and feature gaps

- Cocos `RenderTexture` is now wired to a constrained Xenos colour-target path:
  RGBA8888 textures, non-nested `beginWithClear()` passes, and eDRAM resolve
  back into a sampleable texture. The game and diagnostic probe compile with
  this integration. The probe logs a registration/bind/clear/draw/resolve/
  sample result when run; it has not yet been executed on Xenia or hardware.
  Nested targets, plain uncleared `begin()`, depth/stencil, CPU readback/save,
  context-loss recreation, and targets that do not fit beside the display
  surface are unsupported. The custom-shader blood blur remains disabled.
- Arbitrary custom OpenGL commands and all game-specific shader/texture
  formats have not been inventoried or ported. Compatibility-shim no-ops
  must not be interpreted as rendering support.
- Cocos IME and EditBox text entry use the XAM on-screen keyboard. Desktop
  clipboard paste is unavailable. Closing an edit control suppresses its late
  callback, but the current XSDK wrapper does not expose a way to dismiss an
  already-open XAM keyboard programmatically.
- The Cocos HTTP/HTTPS transport is integrated using the pinned XSDK libcurl
  and Mbed TLS dependencies, with certificate and hostname verification
  enabled. The latest Xbox cross-build includes this code; successful HTTPS
  requests have not been confirmed in Xenia or on hardware. The HTTP-backed
  account and online-level APIs therefore remain unverified at runtime.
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
  --destination build/xbox360/assets \
  --game-lib /path/to/your/Android/libMyGame.so
```

The `--game-lib` option is important: it generates `soundlist.tsv` and
`gametext.tsv` in the runtime asset root using the supplied game binary.
Without it, the game logs that those tables are missing; the sound-ID lookup
table is unavailable and long reconstructed UI strings may be empty. The
Xbox CMake build cannot generate these proprietary-data tables by itself,
because the original game binary is not included in the repository. Add
`--ios-binary /path/to/happywheels` when your own iOS binary is available and
you also want to extract `OW_IOSTEXT` entries.

## Build

The GitHub Actions workflow checks out XSDK, SDL3-Xenon, FAudio-Xenon,
glslang-Xenon, and the pinned XSDK Mbed TLS and libcurl ports. It fetches
Mbed TLS's framework submodule recursively, builds or restores the PowerPC
toolchain, builds the XSDK runtime and shader compiler, fetches and patches
Cocos, configures this CMake project with the XSDK toolchain, then builds and
verifies the game and probe targets.

For a local build, first install/build XSDK, its PowerPC toolchain and the
XSDK-compatible GLSL compiler. From the repository root:

```sh
export XSDK_SDK="$HOME/xsdk"
export XSDK_TOOLCHAIN="$HOME/xsdk-gcc"

# HTTP/HTTPS dependencies are pinned to the revisions used by CI.
mkdir -p thirdparty
git clone https://github.com/xenosworks/mbedtls-xenon thirdparty/mbedtls-xenon
git -C thirdparty/mbedtls-xenon checkout 591b04adbec4bc5582649601f4407506a610162b
git -C thirdparty/mbedtls-xenon submodule update --init --recursive
git clone https://github.com/xenosworks/curl-xenon thirdparty/curl-xenon
git -C thirdparty/curl-xenon checkout a6b70bd06820e1c625f47fe0e592e08c5daaa6b4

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


## Latest upstream Xenia attempt

[Run 48858176490](https://github.com/radmanplays/OpenWheels/actions/runs/48858176490)
successfully started all three XEX processes in upstream Xenia Canary 47c5fe5.
The non-graphics runtime probe exercised XAM save-package create/write/read/
delete/flush operations in Xenia's `save:` mount, and its host-side PulseAudio
capture was non-silent (RMS 524.17). These observations do not prove all
runtime checks passed: the guest UDP log receiver saw no guest messages,
controller input was not observed, and no explicit guest PASS markers were
collected. The direct Xenos probe produced no verified render-target pass;
the Xenia log reported repeated unknown GPU register reads. The game capture
was black and no proprietary game assets were supplied. This is emulator
launch evidence, not a playable-game or hardware pass.

The title's XAM save mount is the persistent writable path. When it cannot be
mounted, the port now uses the emulator/console `cache:` drive for temporary
settings rather than trying to create files under the read-only `game:`
title image. The CI runner mounts Xenia's cache to a known directory and
collects the title log written there.
