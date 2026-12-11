# Xenia Canary smoke testing and local MCP control

The Xbox workflow now has a best-effort Xenia Canary job after the XSDK build.
It downloads the latest native Linux AppImage from
[PeerLoom's Xenia Canary fork](https://github.com/peerloomllc/xenia-canary),
then launches both the diagnostic probe XEX and the game XEX. This is a
community fork, not an official upstream Xenia Canary release. It is used
because its maintainers develop and test the Linux/Vulkan/SDL build natively;
the upstream Linux build remains experimental and incomplete.
The workflow verifies the AppImage against the SHA-256 digest in the GitHub
release metadata when that digest is published.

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

The diagnostic probe exercises Box2D, the Xenos renderer/render target,
controller input, and an FAudio-generated stereo PCM tone. The workflow
records whether the guest emitted its diagnostic log markers and measures
the captured audio level. It also makes a short launch attempt with
`OpenWheelsXboxGame.xex`.

The emulator job is deliberately non-blocking. The PeerLoom fork is based on
Xenia Canary but is not upstream; its Linux build is primarily tested with
Vulkan and SDL audio. A hosted runner's lavapipe device is a software renderer,
not a physical GPU or an Xbox 360. A process that remains open is only a smoke
observation, not proof of a successful game boot. The job must not be described
as a playable-game test unless the guest diagnostics, screenshots, audio, and
actual game flow support that conclusion.

The game XEX is launched without proprietary game assets. Those files are
not stored in this repository, so the menu/gameplay result remains
asset-unverified. Supply a legitimate asset set separately for a complete
gameplay run.

References: [PeerLoom Xenia Canary fork and Linux build notes](https://github.com/peerloomllc/xenia-canary),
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
