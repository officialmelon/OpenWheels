# OpenWheels

**An open-source C++ remake of the *Happy Wheels* mobile game, with desktop, Android and iOS builds plus experimental Xbox 360 platform support (XSDK / Xenos).**

OpenWheels is a function-for-function reconstruction of the Android game (cocos2d-x + Box2D), so
the campaign plays like the original. It also brings in the level editor, online levels from the
browser game, the five browser-only characters, controller support and Quality of Life options.

The Xbox 360 port adds a dedicated PowerPC/XSDK build, a Xenos rendering backend and console
platform adapters. CI currently builds the game and diagnostic XEX files, but the game has **not
yet been verified as playable in Xenia Canary or on a physical Xbox 360**.

![Main menu](docs/screenshots/main-menu.png)

> Unofficial fan project, not affiliated with Fancy Force or Jim Bonacci. The repository contains
> **no game assets**: you need your own copy of the game. See [Legal](#legal).

## Highlights

- **All 73 campaign levels**, with physics checked body by body against the original
  ([parity](docs/PARITY.md))
- **11 characters**: the six mobile ones plus Lawnmower Man, Explorer Guy, Santa Claus,
  Irresponsible Mom and Helicopter Man ([restored characters](docs/RESTORED.md))
- **Level editor** with everything the browser editor can do ([editor](docs/EDITOR_PORT.md))
- **Online levels** from totaljerkface.com, with replays, ratings and login
  ([online levels](docs/FLASH_LEVELS.md))
- **Ghost racing** and **level sharing** with friends on the same Wi-Fi
  ([race](docs/RACE.md), [nearby](docs/NEARBY.md))
- **Controllers, keyboard remapping, blood styles, camera zoom** and more
  ([QoL](docs/QOL.md), [controllers](docs/CONTROLLERS.md))
- **Experimental Xbox 360 support:** XSDK/PowerPC cross-build, Xenos renderer and console
  adapters; see the [Xbox 360 port guide](docs/XBOX360.md) for build outputs and validation limits

The full tour with screenshots and controls is in [docs/FEATURES.md](docs/FEATURES.md).

## Get it

Download the latest build from [Releases](https://github.com/officialmelon/OpenWheels/releases):

- **Windows:** unzip OpenWheels-windows.zip and run OpenWheels.exe
- **Android:** install OpenWheels-release.apk (allow unknown sources)
- **Linux:** unpack OpenWheels-linux-x86_64.tar.gz and run ./OpenWheels
- **macOS, iOS:** unsigned packages when available, otherwise build from source
- **Xbox 360:** experimental unsigned XEX build artifacts are linked from the
  [Xbox 360 port guide](docs/XBOX360.md); they are not a verified playable release

To build it yourself, see [docs/BUILDING.md](docs/BUILDING.md) and the
[Xbox 360 build notes](docs/XBOX360.md).

**Controls on PC:** arrows / WASD to drive and lean, Space for the special action, Z to eject,
Esc to pause, R to restart, F11 for fullscreen. Controllers work too.

## Documentation

- [Features and controls](docs/FEATURES.md)
- [Building from source](docs/BUILDING.md) and project layout
- [Xbox 360 platform support](docs/XBOX360.md): XSDK/Xenos architecture, XEX outputs, asset staging,
  build instructions, supported paths and current validation status
- [Xenia Canary diagnostics and local MCP control](docs/XENIA-CANARY.md): CI probe results,
  virtual display/audio capture and optional local emulator controls
- [Documentation index](docs/README.md): reconstruction, parity and per-module notes
- [Changelog](CHANGELOG.md)

## Credits

Made by [@officialmelon](https://github.com/officialmelon).

*Happy Wheels* was created by **Jim Bonacci** and published by **Fancy Force**
([totaljerkface.com](https://totaljerkface.com)). Online levels belong to their authors.
Built on [cocos2d-x](https://github.com/cocos2d/cocos2d-x) (MIT) and [Box2D](https://box2d.org)
(zlib).

## Legal

OpenWheels is an unofficial, non-commercial fan project, not affiliated with, endorsed by or
sponsored by Fancy Force or Jim Bonacci. *Happy Wheels* is their trademark, and its art, sounds,
text and levels are their property. This repository contains no game assets. If you enjoy
OpenWheels, please support the official game. Full notice: [NOTICE.md](NOTICE.md).

## License

The OpenWheels source code is [MIT](LICENSE), © 2026 officialmelon. It covers only the OpenWheels
code, not Happy Wheels or its assets.
