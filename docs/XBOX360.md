# Xbox 360 port status (XSDK / Xenos)

OpenWheels now has a dedicated Xbox 360 CMake project with a real game
executable target and a separate diagnostic probe. The game target is wired
to the Cocos2d-x engine, the full platform-neutral game/editor source set,
the Xenos renderer and Xbox platform adapters. This is an active port in
development, **not yet a verified playable game**.

## Current build validation

Status reviewed December 14, 2026. The latest completed Xbox build is
[Xbox workflow run 49352942405](https://github.com/radmanplays/OpenWheels/actions/runs/49352942405),
built from `fix/xbox360-level-select-scissor` at source revision
`ed11c79c968ec549965b2334b76675fb9fa4bed2`. This includes the latest
Xbox-specific changes to level-selection clipping, PNG byte order,
font-atlas updates, packed 16-bit pixel conversion and BGRA asset handling.

The three modified source files from that revision have been copied to the
actual PR head branch `port/xbox360-xsdk-bootstrap`. A fresh build on the
PR head was triggered as
[run 49363463645](https://github.com/radmanplays/OpenWheels/actions/runs/49363463645);
it had completed XSDK toolchain/runtime/shader setup, Cocos patching, glslang
and CMake configuration, with the final game/XEX compile in progress at the
time this status was written. The artifact below is from the successfully
completed build of the same source-file contents on the fix branch; it is
not represented as a result from the still-running PR-head workflow.

- [x] XSDK compiler verification, runtime/shader compiler and glslang build.
- [x] Cocos2d-x 3.17.2 fetch and Xbox patch application.
- [x] Xbox CMake configuration.
- [x] Cocos static library and all three Xbox executable targets compiled and linked.
- [x] Non-empty game, graphics-probe and non-graphics runtime-probe XEX files produced and uploaded.
- [x] Standard CI [run 49352942485](https://github.com/radmanplays/OpenWheels/actions/runs/49352942485): unit tests, Python checks, Xbox asset-staging tests and headless build/smoke tests passed.

| Output | Size | SHA-256 |
|---|---:|---|
| `OpenWheelsXboxGame.xex` | 14,974,976 bytes | `b364a83886f83decb7bb770c6c20b910387dbbddb72ee8120fe80533cad36caf` |
| `OpenWheelsXboxProbe.xex` | 2,551,808 bytes | `7522d34dea40fa7e0154f94799c8bf4d874d4e868a455d7eed62828193b31c63` |
| `OpenWheelsXboxRuntimeProbe.xex` | 2,457,600 bytes | `9d63700a283cd5ab31f989defdcef9784ed3575d92f89ddde030218e55a8427a` |

[Download the current Xbox XEX and CA-bundle artifact](https://github.com/radmanplays/OpenWheels/actions/runs/49352942405/artifacts/16791143740).
Artifact ID: `16791143740`; ZIP size: 8,907,102 bytes; ZIP SHA-256:
`43038b5054cd91406a306c269b2435f883dcb33b0979656df2aa7662bc1ed8d6`.
The downloaded archive was integrity-checked, all three outputs were
confirmed non-empty, and the system file inspector identified each as a
Microsoft Xbox 360 executable. The individual hashes above match the build
log. This is cross-build/package verification, not a successful console
launch.

The optional Xenia Canary job in run 49352942405 did not execute any guest
XEX: the workflow's download of the upstream Linux AppImage failed with HTTP
403, so the subsequent probe/game launch step was skipped. The XEX static
instruction scan warns that Xenia skips 156 instructions; that scan is not
an emulator boot test.

## Uploaded asset-bundle validation

The user's uploaded `OpenWheels-Xbox360-Package.zip` was inspected and
tested locally. It was not committed to this repository. Input ZIP SHA-256:
`b0fc0d43ff7ccde4dd0329c8eb8b130740a0a0534ef38ef2e94f277c4656f3dc`.

- 932 asset files were staged byte-for-byte, with no copy/hash mismatches.
- All 322 PNG images decoded; all 196 plist files parsed.
- All 309 OGG files were identified as Vorbis and fully decoded by FFmpeg.
- All five TTF fonts loaded; the seven bitmap-font files' page-image references resolved.
- The active `levelData.plist` contains 7 chapters and 73 campaign levels. All 73 referenced level XML files exist and parse.
- All 176 sprite-sheet plist texture references resolve.
- `gametext.tsv` contains 40 rows; `soundlist.tsv` contains 326 rows. Both have the expected column counts and no duplicate keys.
- **Missing audio assets:** 56 sound names listed in `soundlist.tsv` have no corresponding OGG in this bundle. These include Santa, Elf1, Kid2, Heli and BoomboxHit sounds. Those sound events may be silent until the matching original files are supplied; no substitute clips were fabricated.
- `assets/shared/levels/debug/debug.xml` has malformed nested XML comments, but it is not referenced by the active campaign level list. All 73 active campaign level XML files pass.

The uploaded ZIP included older XEX files. Its graphics-probe and runtime-probe XEXs happen to be byte-identical to the latest artifact; its game XEX is older/different. A refreshed package was prepared locally with the latest game XEX and both current probes while retaining the user's original assets and TSV tables. See the attached refreshed package supplied alongside this documentation.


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

The `--game-lib` option generates `soundlist.tsv` and `gametext.tsv`
from the supplied game binary. It is not required when you already have both
tables: put them in the source assets directory or the staging destination.
The Xbox FileUtils adapter searches `game:/assets/` first and then checks
`game:/` (the directory containing the XEX) for relative resources, so both
package layouts are supported. Do not copy the XEX to the console without
both tables. When the runtime cannot locate them, every sound ID becomes
unavailable and extracted long-form UI text is empty.

Detailed browser-level artwork is a separate, user-supplied asset set. The
online NPC renderer looks for `assets/generated/flash/index.tsv` and matching
PNG files; when they are absent, it deliberately draws simple geometric
stand-ins. To include the detailed NPC skins and browser item art, also pass
the decrypted game SWF and an FFDec installation:

```sh
python3 tools/prepare_xbox_assets.py \
  --source /path/to/your/assets \
  --destination build/xbox360/assets \
  --game-lib /path/to/your/Android/libMyGame.so \
  --flash-swf /path/to/game_e_v1_87_g.dec.swf \
  --ffdec /path/to/ffdec
```

Java must be installed (or provided with `--java`). The extractor writes
`generated/flash/` beneath the staging destination, which is the Xbox
FileUtils asset root. The SWF and FFDec are not bundled in the repository.

The staging command rejects a playable package only when the tables are
neither supplied nor generated. The explicit
`--allow-missing-runtime-tables` option is only for diagnostic staging; it
does not produce a complete playable package. The Xbox CMake build cannot
generate these proprietary-data tables by itself, because the original game
binary is not included in the repository. Add
`--ios-binary /path/to/happywheels` when your own iOS binary is available
and you also want to extract `OW_IOSTEXT` entries.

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


### Latest Xenia CI attempt (December 14, 2026)

[Workflow run 49364970869](https://github.com/radmanplays/OpenWheels/actions/runs/49364970869)
built the PR-head game and both probes successfully, but the optional Xenia
job received HTTP 403 from both GitHub release-asset download routes before
launching the emulator. No guest probe/game results were collected. This is
a download failure, not evidence that the title booted or failed inside Xenia.

The workflow has since been updated to try the same-tag SourceForge mirror
only when upstream GitHub downloads fail and only when the upstream release
metadata provides a SHA-256 digest that the downloaded file matches. It also
checks the AppImage's x86-64 ELF type and reports a clean skipped launch when
no verified binary is available. The runtime-probe input driver now sends BACK
inside its 18-second controller-observation window, rather than after that
window has closed. The updated workflow still needs a fresh Actions run to
verify the fallback path end-to-end.
