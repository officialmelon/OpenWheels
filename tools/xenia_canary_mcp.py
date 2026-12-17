#!/usr/bin/env python3
"""Local stdio MCP server for one Xenia Canary process on Linux.

This intentionally exposes no network listener. Connect an MCP client to this
process over stdio on the same machine that owns the X11 display and uinput
virtual gamepad.
"""
from __future__ import annotations

import atexit
import os
from pathlib import Path
import shutil
import signal
import subprocess
import time
from typing import Any

from mcp.server.fastmcp import FastMCP

mcp = FastMCP("OpenWheels Xenia Canary")

_STATE_DIR = Path(os.environ.get(
    "XENIA_MCP_STATE_DIR",
    str(Path.home() / ".cache" / "openwheels-xenia-mcp"),
)).expanduser()
_STATE_DIR.mkdir(parents=True, exist_ok=True)

_process: subprocess.Popen[bytes] | None = None
_log_handle: Any | None = None
_virtual_pad: Any | None = None
_virtual_pad_ecodes: Any | None = None
_log_path = _STATE_DIR / "xenia-canary.log"
_stdout_log_path = _STATE_DIR / "xenia-canary-stdout.log"


def _resolve_xenia() -> str:
    configured = os.environ.get("XENIA_EXECUTABLE", "xenia_canary")
    candidate = Path(configured).expanduser()
    if candidate.is_file():
        if not os.access(candidate, os.X_OK):
            raise RuntimeError(f"Xenia executable is not executable: {candidate}")
        return str(candidate.resolve())
    found = shutil.which(configured)
    if found:
        return found
    raise FileNotFoundError(
        "Xenia Canary was not found. Set XENIA_EXECUTABLE to its AppImage or binary."
    )


def _running() -> bool:
    return _process is not None and _process.poll() is None


def _close_gamepad() -> None:
    global _virtual_pad, _virtual_pad_ecodes
    if _virtual_pad is not None:
        try:
            _virtual_pad.close()
        finally:
            _virtual_pad = None
            _virtual_pad_ecodes = None


def _gamepad() -> tuple[Any, Any]:
    global _virtual_pad, _virtual_pad_ecodes
    if _virtual_pad is not None:
        return _virtual_pad, _virtual_pad_ecodes
    try:
        from evdev import AbsInfo, UInput, ecodes
    except ImportError as exc:
        raise RuntimeError(
            "Virtual controller support needs python-evdev; install "
            "tools/requirements-xenia-mcp.txt."
        ) from exc

    key_names = [
        "BTN_SOUTH", "BTN_EAST", "BTN_WEST", "BTN_NORTH",
        "BTN_TL", "BTN_TR", "BTN_SELECT", "BTN_START", "BTN_MODE",
        "BTN_THUMBL", "BTN_THUMBR",
        "BTN_DPAD_UP", "BTN_DPAD_DOWN", "BTN_DPAD_LEFT", "BTN_DPAD_RIGHT",
    ]
    key_codes = [getattr(ecodes, name) for name in key_names]
    stick = AbsInfo(0, -32768, 32767, 0, 0, 0)
    trigger = AbsInfo(0, 0, 255, 0, 0, 0)
    events = {
        ecodes.EV_KEY: key_codes,
        ecodes.EV_ABS: [
            (ecodes.ABS_X, stick), (ecodes.ABS_Y, stick),
            (ecodes.ABS_RX, stick), (ecodes.ABS_RY, stick),
            (ecodes.ABS_Z, trigger), (ecodes.ABS_RZ, trigger),
        ],
    }
    try:
        _virtual_pad = UInput(
            events,
            name="Xbox 360 Controller",
            bustype=ecodes.BUS_USB,
            vendor=0x045E,
            product=0x028E,
            version=0x0110,
        )
    except OSError as exc:
        raise RuntimeError(
            f"Could not create /dev/uinput gamepad ({exc}). Enable the Linux "
            "uinput device and grant this user access to it."
        ) from exc
    _virtual_pad_ecodes = ecodes
    # SDL polls controllers; allow it to notice the newly created device.
    time.sleep(0.5)
    return _virtual_pad, _virtual_pad_ecodes


@mcp.tool()
def xenia_start(xex_path: str) -> str:
    """Launch one XEX in Xenia Canary with Vulkan, SDL audio and SDL gamepad input."""
    global _process, _log_handle
    if _running():
        return f"Xenia is already running (PID {_process.pid})."
    xex = Path(xex_path).expanduser().resolve()
    if not xex.is_file() or xex.suffix.lower() != ".xex":
        raise ValueError(f"XEX path must point to an existing .xex file: {xex}")

    executable = _resolve_xenia()
    _log_handle = _stdout_log_path.open("wb")
    command = [
        executable,
        "--gpu=vulkan",
        "--apu=sdl",
        "--hid=sdl",
        f"--log_file={_log_path}",
        "--log_level=3",
        str(xex),
    ]
    env = os.environ.copy()
    env.setdefault("SDL_AUDIODRIVER", "pulseaudio")
    try:
        _process = subprocess.Popen(
            command,
            cwd=str(Path(executable).parent),
            env=env,
            stdout=_log_handle,
            stderr=subprocess.STDOUT,
            start_new_session=True,
        )
    except OSError:
        _log_handle.close()
        _log_handle = None
        raise
    return (
        f"Started Xenia Canary PID {_process.pid} with {xex}. "
        f"Log: {_log_path}. Display: {env.get('DISPLAY', 'unset')}."
    )


@mcp.tool()
def xenia_status() -> dict[str, Any]:
    """Return Xenia process status, PID, exit code and recent emulator log lines."""
    if _process is None:
        state = "not_started"
        pid = None
        return_code = None
    else:
        return_code = _process.poll()
        state = "running" if return_code is None else "exited"
        pid = _process.pid
    tail: list[str] = []
    if _log_path.is_file():
        try:
            tail = _log_path.read_text(encoding="utf-8", errors="replace").splitlines()[-40:]
        except OSError:
            tail = []
    return {
        "state": state,
        "pid": pid,
        "return_code": return_code,
        "log_path": str(_log_path),
        "stdout_log_path": str(_stdout_log_path),
        "recent_log": tail,
    }


@mcp.tool()
def xenia_screenshot() -> str:
    """Capture the current X11 desktop (including the Xenia window) to a PNG."""
    try:
        import mss
    except ImportError as exc:
        raise RuntimeError("Install mss from tools/requirements-xenia-mcp.txt.") from exc
    if not os.environ.get("DISPLAY"):
        raise RuntimeError("DISPLAY is not set; start an X11 or Xvfb display first.")
    output = _STATE_DIR / f"screenshot-{int(time.time())}.png"
    with mss.mss() as capture:
        if len(capture.monitors) < 2:
            raise RuntimeError("No X11 display monitor was detected.")
        capture.shot(mon=1, output=str(output))
    return f"Screenshot saved to {output}"


@mcp.tool()
def xenia_gamepad_button(button: str, pressed: bool) -> str:
    """Press or release an Xbox 360 gamepad button using a Linux virtual device."""
    pad, ecodes = _gamepad()
    names = {
        "a": "BTN_SOUTH", "b": "BTN_EAST", "x": "BTN_WEST", "y": "BTN_NORTH",
        "lb": "BTN_TL", "rb": "BTN_TR", "back": "BTN_SELECT", "start": "BTN_START",
        "guide": "BTN_MODE", "left_stick": "BTN_THUMBL", "right_stick": "BTN_THUMBR",
        "dpad_up": "BTN_DPAD_UP", "dpad_down": "BTN_DPAD_DOWN",
        "dpad_left": "BTN_DPAD_LEFT", "dpad_right": "BTN_DPAD_RIGHT",
    }
    if button not in names:
        raise ValueError(f"Unsupported button '{button}'. Supported: {', '.join(names)}")
    code = getattr(ecodes, names[button])
    pad.write(ecodes.EV_KEY, code, 1 if pressed else 0)
    pad.syn()
    return f"{button} {'pressed' if pressed else 'released'}."


@mcp.tool()
def xenia_gamepad_axis(axis: str, value: float) -> str:
    """Set a stick axis (-1..1) or trigger (0..1) on the virtual Xbox 360 pad."""
    pad, ecodes = _gamepad()
    codes = {
        "left_x": ecodes.ABS_X, "left_y": ecodes.ABS_Y,
        "right_x": ecodes.ABS_RX, "right_y": ecodes.ABS_RY,
        "left_trigger": ecodes.ABS_Z, "right_trigger": ecodes.ABS_RZ,
    }
    if axis not in codes:
        raise ValueError(f"Unsupported axis '{axis}'. Supported: {', '.join(codes)}")
    requested_value = value
    if axis in ("left_trigger", "right_trigger"):
        if not 0.0 <= value <= 1.0:
            raise ValueError("Trigger value must be between 0.0 and 1.0.")
        event_value = round(value * 255.0)
    else:
        if not -1.0 <= value <= 1.0:
            raise ValueError("Stick value must be between -1.0 and 1.0.")
        # XInput convention: positive Y means up; Linux joystick convention is inverted.
        if axis in ("left_y", "right_y"):
            value = -value
        event_value = round(value * 32767)
    pad.write(ecodes.EV_ABS, codes[axis], int(event_value))
    pad.syn()
    return f"{axis} set to {requested_value:.3f}."


@mcp.tool()
def xenia_read_log(lines: int = 100) -> str:
    """Read the latest Xenia log lines (1..300)."""
    if not 1 <= lines <= 300:
        raise ValueError("lines must be between 1 and 300.")
    available = []
    for path in (_log_path, _stdout_log_path):
        if path.is_file():
            available.append(f"--- {path.name} ---")
            available.extend(path.read_text(encoding="utf-8", errors="replace").splitlines()[-lines:])
    return "\n".join(available) if available else "No Xenia log exists yet."


@mcp.tool()
def xenia_stop() -> str:
    """Stop the Xenia process started by this MCP server and release its virtual pad."""
    global _process, _log_handle
    if _process is None:
        _close_gamepad()
        return "Xenia is not running."
    if _process.poll() is None:
        _process.terminate()
        try:
            _process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            _process.kill()
            _process.wait(timeout=3)
    code = _process.returncode
    _process = None
    if _log_handle is not None:
        _log_handle.close()
        _log_handle = None
    _close_gamepad()
    return f"Xenia stopped (exit code {code})."


def _cleanup() -> None:
    try:
        xenia_stop()
    except Exception:
        pass


atexit.register(_cleanup)


if __name__ == "__main__":
    # stdio keeps the controller private to the local MCP client; no TCP port
    # is opened and no remote network control endpoint is created.
    mcp.run(transport="stdio")
