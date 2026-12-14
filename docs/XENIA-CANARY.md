# Xenia Canary smoke testing and local MCP control

The Xbox workflow has an optional emulator diagnostics job after the XSDK
build. It runs only the standalone non-graphics runtime probe and the generic
Xenos graphics probe. It does not launch the full OpenWheels game XEX, and it
does not establish that the main menu or a campaign level boots.
The previous attempt showed that the GitHub release-metadata API itself
returns HTTP 403 from the hosted runner, so an API-driven fallback could not
start. The workflow now uses a pinned SourceForge mirror copy of Xenia
Canary's Linux AppImage, build `ff7fc3b` (13 December 2026), and checks it
against SHA-256
`4a9bb862cdc614e0ac7385dd06638703d79e4ec63a0db08a3f3f08defede1905`
before execution. The checksum is published for that build on the
[Emulation King Xenia Canary build page](https://emulationking.com/microsoft/xbox360/emulator/xeniacanary/).
SourceForge describes its project as an exact mirror of upstream Xenia Canary
but explicitly says it is not affiliated with the project. CI also checks
that the downloaded payload is an x86-64 ELF binary. The pinned build should
be refreshed deliberately when a newer Canary build is selected.
Linux support is experimental, so this job remains diagnostic rather than a
release gate.

## What the CI job provides

- A virtual 1280×720 X11 display using Xvfb.
- A PulseAudio null sink and monitor source, so Xenia has an audio output
  device and the workflow can record the resulting samples.
- Mesa's lavapipe Vulkan software renderer when the runner has its ICD installed.
- A virtual Xbox 360 gamepad via Linux `uinput`, when the hosted runner exposes
  that device.
- Display video, a screenshot, WAV audio capture, Xenia logs, Vulkan device
  information, and a JSON result report uploaded as
  `openwheels-xenia-canary-<run-id>`.

The workflow first launches `OpenWheelsXboxRuntimeProbe.xex`, which makes no
Xenos GPU calls. It checks the patched Box2D solver, XAM saved-game/fallback
file read/write, FAudio stereo PCM playback, and controller input independently.
It then launches `OpenWheelsXboxProbe.xex` to test the direct Xenos render path.
The full game XEX is intentionally omitted from the CI run. The JSON result
keeps runtime success separate from Xenos GPU success. Host audio RMS is
recorded as supporting evidence rather than inferred from FAudio queue
completion alone.

The emulator job is deliberately non-blocking. A hosted runner's lavapipe
device is a software Vulkan renderer, not a physical GPU or an Xbox 360.
Passing the non-graphics runtime probe validates only the checks named above.
A process that remains open is not proof of a successful game boot, and a
passing Xenos probe is still not a playable-game test without the game scene,
assets, controller behaviour, audio and actual game flow being verified.

The CI path does not launch the full game XEX. Therefore it produces no
main-menu or campaign screenshots and makes no gameplay-boot claim. The
standalone probes exercise platform services and the generic renderer only.

References: [upstream Xenia Canary releases](https://github.com/xenia-canary/xenia-canary/releases),
[upstream Xenia Canary Quickstart](https://github.com/xenia-canary/xenia-canary/wiki/Quickstart),
and [upstream Linux build notes](https://github.com/xenia-canary/xenia-canary/blob/canary_experimental/docs/building.md).

## Local Xenia Canary MCP server

The optional `tools/xenia_canary_mcp.py` process is a local, stdio-based MCP
server. It does not open a TCP/HTTP port. It controls a Xenia Canary process
on the same Linux machine and can:

- Start an XEX in Xenia Canary with Vulkan, SDL audio and SDL controller input.
- Report process state and recent logs.
- Capture the current X11 desktop to a PNG.
- Press/release Xbox 360 buttons and set stick/trigger axes using a virtual
  Xbox 360 controller created through `/dev/uinput`.
- Stop the emulator it started.

Install its optional dependencies:

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r tools/requirements-xenia-mcp.txt
```

Set the executable and display for your local Linux desktop, then start the
MCP server using stdio:

```sh
export XENIA_EXECUTABLE=/absolute/path/to/xenia_canary_linux-native.AppImage
export DISPLAY=:0
python tools/xenia_canary_mcp.py
```

Configure your MCP client to start that command as a stdio server. The user
running it needs access to the X11 display and read/write access to
`/dev/uinput` for virtual gamepad controls. The screenshot tool also requires
an active X11 display. If `/dev/uinput` is unavailable, process control,
status, logs, and screenshots can still work; gamepad tools return a clear
error.

This MCP server is intended for local interactive testing. GitHub-hosted
Actions runners are short-lived and are not exposed as a persistent MCP
endpoint; the CI job therefore uploads evidence instead of opening a remote
control port.


## Latest emulator evidence (December 12, 2026)

The upstream Linux AppImage was exercised in
[workflow run 48858176490](https://github.com/radmanplays/OpenWheels/actions/runs/48858176490)
using Xvfb, lavapipe Vulkan, PulseAudio and a virtual uinput gamepad. All
three XEX processes launched and survived their observation windows. The
non-graphics runtime probe created, wrote, read and removed a file under the
XAM save package; Xenia's log shows the save mount and flush calls completing.
The host audio capture during that probe was non-silent (RMS 524.17).

This is not a successful port validation: the XSDK guest log channel did not
deliver its UDP log stream to the runner, the controller A/BACK events were
not observed by the guest, the direct Xenos probe emitted repeated unknown-GPU-
register warnings and no guest PASS markers, and the game capture remained
black. The game was launched without the proprietary asset bundle. The
workflow is being improved to collect XSDK's fallback title log from Xenia's
writable `cache:` mount so the next run can report guest checks rather than
relying on process survival.


## Latest Xenia CI attempt (December 14, 2026)

The December 14 PR-head workflow
[49379141319](https://github.com/radmanplays/OpenWheels/actions/runs/49379141319)
did not launch the emulator: its GitHub release-metadata request returned HTTP
403 and the download step recorded a skip. The current PR-head validation is
[run 49387241240](https://github.com/radmanplays/OpenWheels/actions/runs/49387241240).
Its Xenia job is limited to the two standalone diagnostic XEXs; it does not
launch the full game. The runtime and Xenos probe results are still pending.
