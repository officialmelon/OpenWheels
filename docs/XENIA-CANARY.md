# Xenia Canary diagnostics and local MCP control

The Xbox workflow has an optional, non-blocking Xenia Canary job after the XSDK build.
It runs the standalone non-graphics runtime probe and generic Xenos graphics probe. It does
**not** launch the full OpenWheels game XEX, so it cannot establish that the main menu or a
campaign level boots.

## Latest CI observation

The latest diagnostic run is
[Xbox workflow run 49826434828](https://github.com/radmanplays/OpenWheels/actions/runs/49826434828),
using checksum-verified Xenia Canary build ff7fc3b.

Both diagnostic XEX processes remained alive for their configured observation windows, and
the virtual display/audio capture tools produced artifacts. However, the guest did not report
any explicit PASS markers or guest log stream. The captured audio was silent (RMS 0.0), and
the result JSON recorded:

- Runtime checks: **false** (Box2D, storage, FAudio and completion markers were not observed).
- Controller input: **not observed by the guest** (the host created a virtual pad and sent test
  events, but no guest controller marker was recorded).
- Xenos graphics probe: **false** (no Box2D, render-target or FAudio guest PASS marker was seen).
- Full game test: **not requested**.

The workflow job itself completed successfully because the diagnostic stage is non-blocking
and uploads its evidence even when no guest checks pass. Process survival is not evidence of
a successful title boot or rendering. No physical console is involved.

The [Xenia diagnostic artifact](https://github.com/radmanplays/OpenWheels/actions/runs/49826434828/artifacts/17013428869)
contains the emulator/guest logs, display screenshot and video, WAV capture, and result JSON.
The [XEX build artifact](https://github.com/radmanplays/OpenWheels/actions/runs/49826434828/artifacts/17013862303)
is documented in [XBOX360.md](XBOX360.md).

## What the CI job provides

- A virtual 1280×720 X11 display using Xvfb.
- A PulseAudio null sink and monitor source for audio output and capture.
- Mesa lavapipe Vulkan software rendering where the runner has its ICD installed.
- A virtual Xbox 360 gamepad via Linux uinput, when the hosted runner exposes that device.
- Video, screenshot, WAV audio, emulator logs, guest logs and a JSON result report uploaded as
  openwheels-xenia-canary-<run-id>.

The runtime probe is designed to check the patched Box2D solver, XAM saved-game/fallback
file read/write, FAudio stereo PCM playback and controller input without making Xenos GPU
calls. The graphics probe exercises the direct renderer, a sample texture and an Xenos
colour render-target path. CI reads explicit guest log markers and measures captured audio;
it does not infer a pass from process survival alone.

The emulator job is diagnostic rather than a release gate. Its display and Vulkan backend are
virtual host facilities; lavapipe is software rendering, not an Xbox 360 GPU. Even a passing
standalone probe would validate only the named checks, not the complete OpenWheels game.

## Local Xenia Canary MCP server

The optional tools/xenia_canary_mcp.py process is a local, stdio-based MCP server. It does
not open a TCP/HTTP port. It controls a Xenia Canary process on the same Linux machine and can:

- Start an XEX in Xenia Canary with Vulkan, SDL audio and SDL controller input.
- Report process state and recent logs.
- Capture the current X11 desktop to a PNG.
- Press/release Xbox 360 buttons and set stick/trigger axes using a virtual Xbox 360 controller
  created through /dev/uinput.
- Stop the emulator it started.

Install its optional dependencies:

    python3 -m venv .venv
    . .venv/bin/activate
    python -m pip install -r tools/requirements-xenia-mcp.txt

Set the executable and display for your local Linux desktop, then start the MCP server using
stdio:

    export XENIA_EXECUTABLE=/absolute/path/to/xenia_canary_linux-native.AppImage
    export DISPLAY=:0
    python tools/xenia_canary_mcp.py

Configure your MCP client to start that command as a stdio server. The user running it needs
access to the X11 display and read/write access to /dev/uinput for virtual gamepad controls.
The screenshot tool also requires an active X11 display. Without /dev/uinput, process
control, status, logs and screenshots can still work; gamepad tools return an error.

This server is intended for local interactive testing. GitHub-hosted Actions runners are
short-lived and are not exposed as a persistent MCP endpoint; CI uploads diagnostic evidence
instead of opening a remote control port.
