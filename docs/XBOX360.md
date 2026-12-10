# Xbox 360 port status (XSDK / Xenos)

OpenWheels now has a dedicated Xbox 360 CMake project with a real game
executable target and a separate diagnostic probe. The game target is wired
to the Cocos2d-x engine, the full platform-neutral game/editor source set,
the Xenos renderer and Xbox platform adapters. This is an active port in
development, **not yet a verified playable game**.

## Current build validation

Status reviewed December 10, 2026. The latest completed Xbox build is
[run 48621622438](https://github.com/radmanplays/OpenWheels/actions/runs/48621622438),
built from PR head
`c3c94b1534be29248022abe3e8c830e5c54c3293`. This revision includes the
XSDK libcurl/Mbed TLS HTTP/HTTPS integration and the LAN entropy fix.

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
| Actual HTTPS request on Xenia/hardware | Not tested |
| Emulator boot / gameplay | Not tested |
| Real Xbox 360 hardware | Not tested |

The workflow produced these current-revision outputs:

| Output | Size | SHA-256 |
|---|---:|---|
| `OpenWheelsXboxGame.xex` | 14,958,592 bytes | `0c41c58591abf5adc2d1fa38728d901182ae3c94aa5fd002af3678583f01b8f9` |
| `OpenWheelsXboxProbe.xex` | 958,464 bytes | `b120110279deeaf569adca7a64b7b3b160fc8d26091f45e7a5a7754f95bd1609` |

[Download current-revision Xbox XEX and CA bundle artifact](https://github.com/radmanplays/OpenWheels/actions/runs/48621622438/artifacts/16443227323).
The build log confirms both targets were built, both XEX files were
non-empty, and their SHA-256 hashes were emitted. The artifact ZIP digest is
`7a67c1ab73746ddae1254782e307bc30166087a272b2accd2bdf81fcac785949`.
The workflow's Xenia static instruction scan warns that 156 instructions are
skipped, so this is not an emulator boot result. The artifacts establish
cross-build and packaging success, not playable runtime behavior.

The previous baseline artifact below is retained as historical build evidence;
it is not the current binary.

Status reviewed December 10, 2026. The latest completed Xbox XEX build is
[run 48592297447](https://github.com/radmanplays/OpenWheels/actions/runs/48592297447),
built from source revision
`1556f7620f09b31e4f32c05957b366110a6e1965`. It predates the current
HTTP/TLS integration; the latest source revision is being rebuilt separately.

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

The prior baseline's [standard CI run](https://github.com/radmanplays/OpenWheels/actions/runs/48593447931)
passed unit tests and headless game build/smoke tests. The Xbox build log also
reports that Xenia's static instruction scan skips 144 instructions and that
analysis through those functions is unreliable. This is a scan warning, not
an emulator boot result. Neither Xenia nor real-hardware gameplay has been
confirmed.

## Current revision status

The latest HTTP/TLS-enabled source includes a pinned Mbed TLS 3.6.7 and
XSDK libcurl dependency, a Cocos HTTP-only network source selection, a shipped
CA bundle, and explicit peer/hostname verification. Earlier attempts exposed
two CI integration issues (Cocos network source selection matching two
platform blocks, and the Mbed TLS framework submodule not being checked out);
both were corrected in the workflow and patcher. The latest revision's Xbox
CMake configuration, game/probe link, and XEX packaging must still pass before
the HTTP/TLS build goal can be marked complete. Check the PR's latest workflow
run for the authoritative result.

The last known XEX artifact is from the baseline revision documented above;
do not use it as evidence that the newer HTTP/TLS-enabled sources were built.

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
static archive and the final game executable both linked successfully in the
baseline workflow above.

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
- **HTTP/HTTPS source integration:** Cocos HTTP and download sources use the
  pinned XSDK libcurl port with Mbed TLS. Peer and hostname verification are
  enabled, and the XSDK CA bundle is staged as
  `build/xbox360/assets/cacert.pem`. WebSocket and Socket.IO are excluded
  from the Xbox Cocos network target; the separate TCP/LAN implementation
  remains available. The latest cross-build/link and runtime request path
  still need verification.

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
- The Cocos HTTP/HTTPS transport is now integrated in source using the pinned
  XSDK libcurl and Mbed TLS dependencies, with certificate and hostname
  verification enabled. The latest Xbox cross-build and XEX outputs still
  need verification, and successful HTTPS requests have not been confirmed
  in Xenia or on hardware. The HTTP-backed account and online-level APIs
  therefore remain unverified at runtime.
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
