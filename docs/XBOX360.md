# Xbox 360 status (xsdk)

OpenWheels is **not yet ported to the Xbox 360**. The `xbox360/` CMake
project builds an isolated diagnostic executable and separate object-level
compile targets for the patched Cocos translation units and the platform-neutral
OpenWheels game/editor source tree. It does not yet link the Cocos engine and
game objects into a playable Xbox application.

The current branch now has both a diagnostic bootstrap and an initial Cocos/Xenos integration layer. The full game is not yet a playable Xbox title. The Xbox CMake project also has an object-only target for the platform-neutral OpenWheels source tree (including the game/editor, input, online and QoL modules) plus the game entry point. This target improves cross-compile coverage, but it does not link the objects into the probe or a game XEX.

The diagnostic target exercises several real parts of the Xbox target:

- XEX packaging through `xsdk_add_xex`;
- cross-compilation of OpenWheels' modified Box2D source;
- a fixed-step Box2D gravity/contact smoke test;
- Xenos GPU initialization and 720p presentation;
- a GLSL vertex/fragment pair compiled through XSDK's `glslang-xenon` + xost shader pipeline;
- a reusable Xenos 2D renderer module for solid or textured triangle-list batches (up to 65,536 vertices), with indexed drawing, a fence-protected upload buffer, tiled RGBA8 texture uploads, UV sampling, MVP constants and Cocos blend-factor mapping; the probe draws a procedural checker sprite;
- a Cocos triangle bridge that converts `V3F_C4B_T2F`-style vertices, retains 16-bit indices, applies the Cocos projection matrix, and splits large Cocos batches into Xenos index packets;
- text rendering through `xsdk_text_*`;
- controller polling through `XamInputGetState`;
- controller vibration through `XamInputSetState`;
- compilation of the game's XAM-backed controller provider, which maps all four XInput ports into OpenWheels' existing controller abstraction;
- an XAM saved-game package adapter that mounts a title-specific `save:` drive and exposes `save:/OpenWheels/` as the writable path;
- orderly GPU/presentation shutdown.

The in-progress game integration also includes an XSDK-backed Cocos `GLView` frame lifecycle, Xenos scissor mapping, an initial `CCRenderer` triangle/texture bridge, and Xenos implementations of `FFDrawNode`, `TerrainNode` and Box2D debug-draw geometry. The optional offscreen blood blur and GL post-processing are disabled on Xbox until Xenos render targets are implemented. The Cocos integration and game sources are still separate object-level compile targets; the uploaded XEX is still the separate probe, not the game.

It uses no Happy Wheels assets and does not redistribute any proprietary game
content. The Box2D check is a small runtime smoke test, not the project's
campaign physics parity suite.

## Requirements

- Linux or Windows with WSL 2.
- A built [xenosworks/xsdk](https://github.com/xenosworks/xsdk) checkout.
- The xsdk PowerPC C/C++ toolchain installed separately.
- CMake 3.25+, Ninja and Python 3.11+, as required by xsdk.
- An RGH/JTAG Xbox 360 or another environment that can run unsigned XEX
  homebrew. A retail Xbox 360 cannot run these unsigned titles.

Follow the upstream [xsdk getting-started guide](https://github.com/xenosworks/xsdk/blob/main/docs/GETTING_STARTED.md)
to build xsdk and install its toolchain. The paths below follow that guide.

## Build the bootstrap XEX

From the OpenWheels repository root, assuming the SDK checkout and its
PowerPC toolchain are already built:

```sh
export XSDK_SDK="$HOME/xsdk"
export XSDK_TOOLCHAIN="$HOME/xsdk-gcc"

cmake -S xbox360 -B build/xbox360 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$XSDK_SDK/cmake/xsdk.cmake" \
  -DXSDK_TOOLCHAIN="$XSDK_TOOLCHAIN" \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build/xbox360
```

The output is:

```text
build/xbox360/OpenWheelsXboxProbe.xex
```

The probe uses title ID `0x4F575850` (`OWXP`) so that this diagnostic
title has a separate save namespace. Choose and verify a unique title ID
before turning a future game build into a distributable title.

The GitHub Actions workflow checks out the xsdk and `glslang-xenon` sources,
builds the documented PowerPC C/C++ toolchain, builds `libxsdk.a`, xost and
the XSDK-compatible GLSL front end, then uses the same CMake cross-build and
uploads the XEX as an Actions artifact.
It uses a longer timeout because the C++ cross-toolchain is built from source.
This validates the cross-compiler/linker/packaging path; it is not a hardware
test.

## Run and inspect

Copy the XEX to a directory on the console and launch it from a homebrew
dashboard or file manager. Before opening the display, the probe runs its
Box2D gravity/contact test. Its log reports whether the body settled near the
expected floor height. It then draws a coloured 2D quad with the Xenos shader
pipeline over a colour-changing background, with diagnostic text on top. Move
the left stick to change the background, hold A to test vibration, and press
Back to exit.

xsdk writes `OpenWheelsXboxProbe.log` beside the XEX. Inspect that log for
the Box2D result, initialization errors and display dimensions. Xenia can be
used for an additional smoke check, but xsdk's own documentation cautions
that Xenia is not a substitute for testing on the console.

## What remains before this is an OpenWheels port

The current bootstrap is intentionally not described as a playable port. The Cocos/Xenos work added since the bootstrap is not yet a complete runtime: selected source files are compiled as object-level probes, but the complete Cocos engine and OpenWheels executable are not yet linked into the Xbox title. At
minimum, the following engineering work remains:

| Cocos2d-x build | Cross-compile and link cocos2d-x 3.17.2 and its required dependencies for PowerPC/xsdk; replace incompatible prebuilt libraries | Selected patched Cocos translation units are compile-checked; the complete engine library is not built or linked |
| Cocos platform layer | Implement the platform application, file utilities, writable paths, system services and lifecycle required by Cocos | XSDK `GLView` and XAM-backed storage/FileUtils adapters added; full engine platform build and lifecycle testing remain |
| Renderer | Implement a Cocos renderer backed by xsdk's Xenos GPU API; support sprites, batching, geometry, blending, textures and render targets | Initial triangle batching, common blend factors, basic RGBA textures, scissor mapping and `FFDrawNode` triangle/line/point geometry added; render targets, arbitrary GL custom commands, compressed textures and hardware validation remain |
| Shaders | Inventory the game's GLSL, compile with xost and rewrite unsupported shader constructs | Two simple Xenos shader pairs compile into the probe; game shader inventory/conversion remains |
| Input | Map the controller to gameplay and menus; provide a virtual pointer/touch adapter for touchscreen-oriented UI | XAM provider plus shared PadInput, tilt, haptics, menu-focus and binding sources are in the Xbox compile targets; pointer/touch adaptation and end-to-end runtime testing remain |
| Audio | Adapt Cocos AudioEngine to a supported Xbox audio implementation; verify OGG decoding and concurrent effects | FAudio-Xenon/SDL3-Xenon static build added; AudioEngine adapter added for Ogg Vorbis multi-voice playback. Runtime and audio-mix validation remain |
| Storage | Implement Cocos FileUtils/UserDefault equivalents with Xbox paths and XAM save packages | XAM save adapter and FileUtils delegate are compiled separately; AppDelegate mounts the package and installs the delegate before accessing UserDefault. Runtime/package validation remains |
| Physics | Build and link the modified Box2D sources; run the Xbox probe's fixed-step gravity/contact smoke test; then run the full campaign parity suite | Box2D PowerPC build succeeded in the earlier verified probe; current game still requires full engine link and parity testing |
| Assets and content | Define a user-supplied asset staging layout and load the required game data without committing proprietary assets | `game:/assets/` resource root selected; package staging and actual game asset loading remain |
| Full game validation | Run campaign levels, editor features and supported online flows on actual hardware | Not started |


The Xbox audio backend lives in `src/platform/xbox360/XboxAudioEngine.cpp`. It keeps the Cocos AudioEngine-facing API and uses FAudio-Xenon for XAudio2-style voices, with SDL3-Xenon feeding XSDK audio output. Ogg Vorbis tracks are decoded into float PCM, then submitted as independent FAudio source voices; pause/resume, loop changes, seeking, volume and finish callbacks are handled by the adapter. The current decoder accepts mono/stereo Ogg Vorbis. MP3 tracks must be converted during staging because the Xenon FAudio build does not provide an MP3 decoder. Run `python3 tools/prepare_xbox_assets.py --source /path/to/your/assets --destination build/xbox360/assets`; the Xbox FileUtils delegate maps an original `.mp3` request to its staged same-stem `.ogg` file. No assets are included in this repository. Hardware audio latency, format compatibility and sustained multi-voice playback still need console validation.

The storage adapter lives at `src/platform/xbox360/XboxSaveStore.cpp`. It mounts an XAM saved-game package using the XSDK `XSDK_XAM_USER_NONE` account, creates `save:/OpenWheels/`, exposes that as the Cocos writable directory, and flushes/unmounts on normal shutdown. `AppDelegate` calls the mount routine and installs the Xbox `FileUtils` delegate before reading `UserDefault`. The adapter and startup path still need end-to-end console validation.

The controller provider lives at `src/platform/xbox360/XboxGamepad.cpp` and implements the same `openwheels::pad::installPlatformProvider()` contract as the existing desktop and Android providers. It maps all four XAM controller ports, analog sticks, triggers, face/shoulder buttons, D-pad, Guide, Back/Start and rumble. `AppDelegate` invokes `openwheels::pad::install()`, which connects this provider to the shared gamepad and per-frame gameplay input code. Those sources are now included in the Xbox object compile target, but they are not yet linked into the game executable or verified on hardware.

The standalone project is kept separate from the root CMake build so that
Windows, Linux, macOS, Android and iOS configurations are not affected by
the xsdk cross-toolchain.

## Why this is a separate target

The root CMake project builds cocos2d-x 3.17.2 and uses platform-specific
dependencies and entry points for the existing desktop/iOS targets. The
Windows dependency prebuilts are 32-bit x86, and the other platform libraries
are not PowerPC Xbox libraries. They cannot be linked into an Xbox XEX.

xsdk exposes a low-level Xenos GPU API, not an existing Cocos2d-x/OpenGL
backend. A successful probe build therefore validates the SDK integration,
Box2D cross-compilation and basic XEX runtime, not the game renderer or the
complete Cocos runtime.

Useful references:

- [OpenWheels build configuration](../CMakeLists.txt)
- [OpenWheels platform source tree](../src/platform/)
- [OpenWheels modified Box2D](../thirdparty/box2d/README.md)
- [OpenWheels custom DrawNode](../src/game/render/FFDrawNode.cpp)
- [OpenWheels blood compositor](../src/qol/BloodCompositor.cpp)
- [OpenWheels audio controller](../src/game/audio/SoundController.h)
- [xsdk CMake toolchain](https://github.com/xenosworks/xsdk/blob/main/cmake/xsdk.cmake)
- [xsdk GPU API](https://github.com/xenosworks/xsdk/blob/main/include/xsdk/gpu.h)
- [xsdk text API](https://github.com/xenosworks/xsdk/blob/main/include/xsdk/text.h)
- [xsdk pitfalls](https://github.com/xenosworks/xsdk/blob/main/docs/PITFALLS.md)
