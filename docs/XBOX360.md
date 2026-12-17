# Xbox 360 platform support (XSDK / Xenos)

OpenWheels has an experimental Xbox 360 platform port with a dedicated PowerPC/XSDK CMake
build, an Xenos renderer, a Cocos2d-x 3.17.2 integration and Xbox-specific platform services.
The CMake project builds the OpenWheels game and two separate diagnostic titles. This is
platform-support work, not a claim that the full game has been verified as playable.

## Current build and validation

Current source revision: 71538b48313953ea4036cef8677c42026c0a00cc on
port/xbox360-xsdk-bootstrap.

- [CI run 49826434903](https://github.com/radmanplays/OpenWheels/actions/runs/49826434903) passed
  the unit tests, Xbox asset-staging tests, headless game build and smoke tests.
- [XSDK build run 49826434828](https://github.com/radmanplays/OpenWheels/actions/runs/49826434828)
  completed successfully. It built the Cocos engine, the full Xbox game target and both
  diagnostic targets, then uploaded the XEX artifacts.
- [XEX artifact](https://github.com/radmanplays/OpenWheels/actions/runs/49826434828/artifacts/17013862303)
  contains the game, graphics probe, runtime probe and staged CA bundle. Artifact ZIP SHA-256:
  2cdccf6f7c240b524eba94423817a2f8b4e2bea62a3a5d1e5bbea336b366a1e9.

The Xenia Canary job in the same workflow ran the two diagnostic titles, not the full game.
Both emulator processes remained alive for their observation windows, but the diagnostics
recorded no guest PASS markers, no guest log stream and no non-silent audio. The result report
therefore marked runtime checks and the Xenos GPU probe as not passed / unverified. The job
completed because this diagnostic stage is non-blocking; its green workflow status does not mean
the guest checks passed. See the [Xenia diagnostic artifact](https://github.com/radmanplays/OpenWheels/actions/runs/49826434828/artifacts/17013428869)
for its logs, screenshot, video and audio capture.

The full game XEX was not launched by this CI workflow. No physical Xbox 360 test is claimed.
Build success verifies the cross-compile and packaging path, not game boot, rendering correctness,
gameplay or hardware performance.

## Build targets

| CMake target | Purpose | XEX title ID |
|---|---|---|
| OpenWheelsXboxGame | Full OpenWheels game linked to Cocos and Xbox adapters | 0x4F57474D |
| OpenWheelsXboxProbe | Direct Xenos graphics and low-level diagnostic probe | 0x4F575850 |
| OpenWheelsXboxRuntimeProbe | Non-graphics Box2D, storage, audio and controller diagnostic | 0x4F575250 |

Expected outputs:

    build/xbox360/OpenWheelsXboxGame.xex
    build/xbox360/OpenWheelsXboxProbe.xex
    build/xbox360/OpenWheelsXboxRuntimeProbe.xex

## Platform integration

- **Build system:** a separate CMake project cross-compiles with the XSDK PowerPC toolchain.
  It builds or links the pinned Cocos2d-x engine, OpenWheels game sources, Box2D, FreeType,
  zlib, libpng, libjpeg-turbo, SDL3-Xenon, FAudio-Xenon, XSDK libcurl and Mbed TLS.
- **Rendering:** Xenos triangle-list rendering, indexed Cocos batches, RGBA textures, texture
  filtering/address modes, UV sampling, MVP constants, supported blend factors, scissor mapping,
  GPU fences and a constrained offscreen colour-target path. The current bridge submits Cocos'
  packed 24-byte vertex format directly, using normalized RGBA8 attributes rather than
  expanding colours into temporary float arrays.
- **Cocos integration:** patched Cocos render-queue submission and texture handling, Xbox
  application entry point, frame/presentation lifecycle, GLView, FileUtils and packaged-font
  resolution. tools/patch_cocos_xbox360.py applies guarded source edits to the fetched engine;
  the compatibility GL header is for compilation and is not a desktop OpenGL runtime.
- **Game drawing:** Xbox-specific geometry paths for polygon/DrawNode content, terrain and
  Box2D debug drawing. Large level polygons retain their visual outline; physics fixtures are
  only created when the polygon is within Box2D's vertex limit.
- **Audio:** FAudio-Xenon mixed through SDL3-Xenon, with mono/stereo Ogg Vorbis decoding.
  tools/prepare_xbox_assets.py can transcode supported source audio to OGG using FFmpeg.
- **Storage and text input:** XAM saved-game package storage and an XAM on-screen keyboard
  adapter for Cocos EditBox/IME. The keyboard is polled asynchronously from the frame loop.
- **Controllers:** XAM polling for up to four controller ports, buttons, analog sticks, triggers
  and vibration; vibration is stopped when no longer requested.
- **Networking:** existing TCP/LAN discovery and level-transfer paths are included. Cocos
  HTTP/download sources are linked to XSDK libcurl and Mbed TLS with peer and hostname
  verification enabled. The Xbox Cocos target excludes WebSocket/Socket.IO sources.
- **Renderer optimization:** the latest Xbox-only renderer change removes per-batch Cocos colour
  conversion and large temporary upload staging arrays. It reduces CPU-side copying and memory
  use in the renderer path; no Xbox frame-rate benchmark has been recorded.

## Asset staging

The repository does not include proprietary Happy Wheels assets. Stage your own game assets
beside the game XEX:

    python3 tools/prepare_xbox_assets.py --source /path/to/your/assets --destination build/xbox360/assets

A playable asset tree needs both soundlist.tsv and gametext.tsv. Supply them in the source
asset directory or destination, or use --game-lib /path/to/your/Android/libMyGame.so to
generate them. The Xbox FileUtils path resolution checks game:/assets/ and then the title
root for relative files.

For detailed browser NPC and item artwork, also supply a decrypted game SWF and FFDec:

    python3 tools/prepare_xbox_assets.py \
      --source /path/to/your/assets \
      --destination build/xbox360/assets \
      --game-lib /path/to/your/Android/libMyGame.so \
      --flash-swf /path/to/game_e_v1_87_g.dec.swf \
      --ffdec /path/to/ffdec

Java must be installed or selected with --java. These inputs are user-supplied and are not
bundled. Without the extracted Flash art index, browser NPCs and items deliberately use
geometric stand-ins. Diagnostic-only staging may omit runtime tables with
--allow-missing-runtime-tables; that output is not a complete playable asset package.

## Local build

Install the XSDK PowerPC toolchain and shader compiler first, then set the paths used by
the XSDK CMake toolchain:

    export XSDK_SDK="$HOME/xsdk"
    export XSDK_TOOLCHAIN="$HOME/xsdk-gcc"

Fetch the pinned Cocos engine and source dependencies:

    bash tools/fetch_engine.sh --xbox

Fetch the XSDK TLS/HTTP ports at the revisions used by CI:

    mkdir -p thirdparty
    git clone https://github.com/xenosworks/mbedtls-xenon thirdparty/mbedtls-xenon
    git -C thirdparty/mbedtls-xenon checkout 591b04adbec4bc5582649601f4407506a610162b
    git -C thirdparty/mbedtls-xenon submodule update --init --recursive
    git clone https://github.com/xenosworks/curl-xenon thirdparty/curl-xenon
    git -C thirdparty/curl-xenon checkout a6b70bd06820e1c625f47fe0e592e08c5daaa6b4

The Xbox workflow checks out the matching XSDK, SDL3-Xenon and FAudio-Xenon dependencies.
With those source trees available under thirdparty/, configure and build:

    cmake -S xbox360 -B build/xbox360 -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE="$XSDK_SDK/cmake/xsdk.cmake" \
      -DXSDK_TOOLCHAIN="$XSDK_TOOLCHAIN" \
      -DCMAKE_BUILD_TYPE=Release

    cmake --build build/xbox360 --target \
      OpenWheelsXboxGame OpenWheelsXboxProbe OpenWheelsXboxRuntimeProbe

Use PowerPC/XSDK-built dependencies. Desktop prebuilt libraries in the standard Cocos
dependency bundle are not valid Xbox link inputs.

## Scope and limitations

- The current Cocos RenderTexture path supports small RGBA8888 colour-only targets using
  cleared, non-nested render passes. Depth/stencil, nested or uncleared passes, CPU readback,
  and context-loss recreation are not implemented. The custom-shader blood blur remains disabled.
- Arbitrary game-specific OpenGL commands and every shader/texture format have not been ported.
  The compatibility header includes declarations and no-op fallbacks for unused Cocos paths;
  it must not be interpreted as general OpenGL support.
- Cocos WebSocket/Socket.IO are excluded. HTTP/HTTPS source integration is built, but network
  requests and online account/level flows have not been verified at runtime.
- Application::openURL() has no Xbox browser implementation.
- XAM keyboard input has no programmatic dismissal path in the current adapter; cancelling an
  EditBox clears its completion callback but does not close an already-open system keyboard.
- Tilt steering is unsupported because the current Xbox input API exposes no motion sensor.
- Packaged TTF files are required; there is no system Fontconfig font lookup.
- The game XEX is not self-contained: it requires the user's game assets and runtime tables.

For Xenia CI methodology and the exact diagnostic result interpretation, see
[Xenia Canary diagnostics](XENIA-CANARY.md).

## References

- [XSDK getting started](https://github.com/xenosworks/xsdk/blob/main/docs/GETTING_STARTED.md)
- [XSDK CMake toolchain](https://github.com/xenosworks/xsdk/blob/main/cmake/xsdk.cmake)
- [XSDK GPU API](https://github.com/xenosworks/xsdk/blob/main/include/xsdk/gpu.h)
- [XSDK pitfalls](https://github.com/xenosworks/xsdk/blob/main/docs/PITFALLS.md)
- [Xbox CMake project](../xbox360/CMakeLists.txt)
- [Cocos patch script](../tools/patch_cocos_xbox360.py)
- [Xbox asset staging tool](../tools/prepare_xbox_assets.py)
