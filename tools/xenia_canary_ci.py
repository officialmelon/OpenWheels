#!/usr/bin/env python3
"""Best-effort Xenia Canary smoke runner for Xbox 360 XEX artifacts.

The runner captures the Xvfb display and PulseAudio null-sink monitor. It
never treats a process that merely stayed alive as proof of playable gameplay.
"""
from __future__ import annotations

import argparse
import array
import json
import math
import os
from pathlib import Path
import shutil
import signal
import socket
import struct
import subprocess
import threading
import sys
import time
from typing import Any


def write_json(path: Path, payload: dict[str, Any]) -> None:
    path.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def run_capture(command: list[str], log_path: Path) -> subprocess.Popen[bytes] | None:
    if shutil.which(command[0]) is None:
        log_path.write_text(f"capture tool not found: {command[0]}\n", encoding="utf-8")
        return None
    log = log_path.open("wb")
    try:
        process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT)
    except OSError as exc:
        log.write(f"could not start capture: {exc}\n".encode())
        log.close()
        return None
    process._ow_log_handle = log  # type: ignore[attr-defined]
    return process


def finish_capture(process: subprocess.Popen[bytes] | None, timeout: float = 12.0) -> int | None:
    if process is None:
        return None
    try:
        return_code = process.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        process.terminate()
        try:
            return_code = process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            process.kill()
            return_code = process.wait(timeout=3)
    log = getattr(process, "_ow_log_handle", None)
    if log:
        log.close()
    return return_code


class GuestLogReceiver:
    """Capture the XSDK net_log.txt UDP stream on loopback only."""

    def __init__(self, output_dir: Path) -> None:
        self.output_dir = output_dir
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("127.0.0.1", 0))
        self.sock.settimeout(0.25)
        self.port = int(self.sock.getsockname()[1])
        self._active_path: Path | None = None
        self._lock = threading.Lock()
        self._stop = threading.Event()
        self._thread = threading.Thread(target=self._receive, daemon=True)
        self._thread.start()

    def begin_title(self, label: str, xex: Path) -> Path:
        # XSDK reads this beside the XEX and emits sequenced UDP log datagrams.
        net_config = xex.parent / "net_log.txt"
        net_config.write_text(f"127.0.0.1 {self.port}\n", encoding="ascii")
        guest_log = self.output_dir / f"xenia-{label}-guest.log"
        guest_log.write_text(
            f"# XSDK guest log for {label}; loopback UDP port {self.port}\n",
            encoding="utf-8",
        )
        with self._lock:
            self._active_path = guest_log
        return guest_log

    def _receive(self) -> None:
        while not self._stop.is_set():
            try:
                packet, peer = self.sock.recvfrom(4096)
            except socket.timeout:
                continue
            except OSError:
                break
            if len(packet) < 4:
                continue
            sequence = struct.unpack("!I", packet[:4])[0]
            message = packet[4:].decode("utf-8", errors="replace")
            with self._lock:
                path = self._active_path
            if path is not None:
                try:
                    with path.open("a", encoding="utf-8") as stream:
                        stream.write(f"[{sequence:06d} from {peer[0]}] {message}")
                        if not message.endswith("\n"):
                            stream.write("\n")
                except OSError:
                    pass

    def close(self) -> None:
        self._stop.set()
        try:
            self.sock.close()
        except OSError:
            pass
        self._thread.join(timeout=1.0)


def make_virtual_gamepad() -> tuple[Any | None, str]:
    """Create an SDL-recognisable Xbox 360 pad when Linux uinput is available."""
    try:
        from evdev import AbsInfo, UInput, ecodes
    except ImportError:
        return None, "python-evdev unavailable"

    try:
        key_codes = [
            ecodes.BTN_SOUTH, ecodes.BTN_EAST, ecodes.BTN_WEST, ecodes.BTN_NORTH,
            ecodes.BTN_TL, ecodes.BTN_TR, ecodes.BTN_SELECT, ecodes.BTN_START,
            ecodes.BTN_MODE, ecodes.BTN_THUMBL, ecodes.BTN_THUMBR,
            ecodes.BTN_DPAD_UP, ecodes.BTN_DPAD_DOWN,
            ecodes.BTN_DPAD_LEFT, ecodes.BTN_DPAD_RIGHT,
        ]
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
        device = UInput(
            events,
            name="Xbox 360 Controller",
            bustype=ecodes.BUS_USB,
            vendor=0x045E,
            product=0x028E,
            version=0x0110,
        )
        return device, "virtual Xbox 360 gamepad created"
    except Exception as exc:  # runner kernel/device permissions vary
        return None, f"virtual gamepad unavailable: {type(exc).__name__}: {exc}"


def send_button(device: Any, name: str, pressed: bool) -> None:
    from evdev import ecodes
    mapping = {
        "a": ecodes.BTN_SOUTH,
        "back": ecodes.BTN_SELECT,
    }
    device.write(ecodes.EV_KEY, mapping[name], 1 if pressed else 0)
    device.syn()


def send_axis(device: Any, axis: str, value: float) -> None:
    from evdev import ecodes
    codes = {"left_x": ecodes.ABS_X, "left_y": ecodes.ABS_Y}
    # Linux joystick Y grows down; the probe's XInput-style Y grows up.
    if axis == "left_y":
        value = -value
    device.write(ecodes.EV_ABS, codes[axis], max(-32768, min(32767, round(value * 32767))))
    device.syn()


def wav_rms(path: Path) -> float | None:
    import wave
    if not path.exists() or path.stat().st_size <= 44:
        return None
    try:
        with wave.open(str(path), "rb") as stream:
            raw = stream.readframes(stream.getnframes())
            samples = array.array("h")
            samples.frombytes(raw[: len(raw) - (len(raw) % samples.itemsize)])
            if not samples:
                return None
            if sys.byteorder != "little":
                samples.byteswap()
            mean_square = sum(int(sample) * int(sample) for sample in samples) / len(samples)
            return round(math.sqrt(mean_square), 2)
    except (wave.Error, OSError, EOFError):
        return None


def run_title(
    label: str,
    xex: Path,
    xenia: Path,
    out_dir: Path,
    seconds: int,
    display: str,
    audio_monitor: str,
    guest_logs: GuestLogReceiver,
) -> dict[str, Any]:
    result: dict[str, Any] = {
        "title": label,
        "xex": str(xex),
        "duration_seconds": seconds,
        "status": "not_started",
    }
    if not xex.is_file():
        result.update(status="missing_xex", error=f"XEX does not exist: {xex}")
        return result

    stem = f"xenia-{label}"
    # Xenia runs with cwd set to the AppImage directory. Resolve every
    # artifact path before changing cwd so logs and captures stay under output.
    host_log = (out_dir / f"{stem}-host.log").resolve()
    xenia_log = (out_dir / f"{stem}-emulator.log").resolve()
    guest_log = guest_logs.begin_title(label, xex)
    result["guest_log"] = str(guest_log)
    result["guest_log_channel"] = "loopback UDP via XSDK net_log.txt"
    video_file = (out_dir / f"{stem}-display.mp4").resolve()
    audio_file = (out_dir / f"{stem}-audio.wav").resolve()
    screenshot = (out_dir / f"{stem}-screenshot.png").resolve()

    pad, pad_message = make_virtual_gamepad()
    result["controller"] = pad_message

    video_cmd = [
        "ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
        "-f", "x11grab", "-framerate", "10", "-video_size", "1280x720",
        "-i", display, "-t", str(seconds),
        "-an", "-c:v", "libx264", "-preset", "ultrafast",
        "-pix_fmt", "yuv420p", str(video_file),
    ]
    audio_cmd = [
        "ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
        "-f", "pulse", "-i", audio_monitor, "-t", str(seconds),
        "-ac", "2", "-ar", "48000", "-c:a", "pcm_s16le", str(audio_file),
    ]
    video_recorder = run_capture(video_cmd, (out_dir / f"{stem}-video-capture.log").resolve())
    audio_recorder = run_capture(audio_cmd, (out_dir / f"{stem}-audio-capture.log").resolve())

    env = os.environ.copy()
    env["DISPLAY"] = display
    env.setdefault("SDL_AUDIODRIVER", "pulseaudio")
    env["PULSE_SINK"] = "xenia_sink"
    # Keep GTK on the virtual X11 display and avoid querying an unavailable
    # desktop accessibility bus on the hosted runner.
    env["GDK_BACKEND"] = "x11"
    env["NO_AT_BRIDGE"] = "1"
    env["GTK_A11Y"] = "none"

    # Run from the emulator directory for adjacent config/data files, while
    # using absolute paths for both the executable and diagnostics.
    emulator_command = [
        str(xenia.resolve()),
        "--gpu=vulkan",
        "--apu=sdl",
        "--hid=sdl",
        f"--log_file={xenia_log}",
        "--log_level=3",
        str(xex.resolve()),
    ]
    debugger = shutil.which("gdb") if os.environ.get("XENIA_GDB_TRACE") == "1" else None
    if debugger:
        command = [
            debugger, "-q", "--batch", "--return-child-result",
            "-ex", "set pagination off",
            "-ex", "set confirm off",
            "-ex", "set debuginfod enabled off",
            "-ex", "run",
            "-ex", "thread apply all bt full",
            "--args", *emulator_command,
        ]
        result["debugger"] = "gdb"
    else:
        command = emulator_command
    result["command"] = command

    process = None
    started = time.monotonic()
    try:
        with host_log.open("wb") as output:
            process = subprocess.Popen(
                command,
                cwd=str(xenia.parent),
                env=env,
                stdout=output,
                stderr=subprocess.STDOUT,
                start_new_session=True,
            )
            result["pid"] = process.pid
            result["status"] = "started"
            # Give the guest a moment to initialize, then snapshot its display.
            time.sleep(min(8.0, max(2.0, seconds / 4)))
            if process.poll() is None and shutil.which("ffmpeg"):
                subprocess.run(
                    [
                        "ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
                        "-f", "x11grab", "-video_size", "1280x720", "-i", display,
                        "-frames:v", "1", str(screenshot),
                    ],
                    check=False,
                    timeout=12,
                    stdout=subprocess.DEVNULL,
                    stderr=subprocess.DEVNULL,
                )

            # The probe reacts to A with rumble, a stick move with a colour
            # change, and BACK by leaving the frame loop.
            if pad is not None and process.poll() is None:
                try:
                    send_axis(pad, "left_x", 0.6)
                    send_button(pad, "a", True)
                    time.sleep(1.0)
                    send_button(pad, "a", False)
                    send_axis(pad, "left_x", 0.0)
                    result["controller_test"] = "A/left-stick injected"
                except Exception as exc:
                    result["controller_test"] = f"input injection failed: {exc}"

            # The runtime probe's controller observation loop lasts 18 seconds.
            # Send BACK at 14 seconds from launch so it is observed inside that
            # window; the previous end-of-sample timing sent it after polling
            # had already stopped. The graphics probe keeps its longer window.
            back_deadline = started + (
                14.0 if label == "runtime" else max(0.0, seconds - 2.0)
            )
            while process.poll() is None:
                wait_left = back_deadline - time.monotonic()
                if wait_left <= 0.0:
                    break
                time.sleep(min(0.25, wait_left))

            if pad is not None and process.poll() is None:
                try:
                    send_button(pad, "back", True)
                    time.sleep(0.35)
                    send_button(pad, "back", False)
                    result["controller_exit"] = "BACK sent"
                except Exception as exc:
                    result["controller_exit"] = f"BACK unavailable: {exc}"

            if process.poll() is None:
                try:
                    process.wait(timeout=2.5)
                    result["status"] = "exited"
                except subprocess.TimeoutExpired:
                    result["status"] = "survived_runtime_window"
                    process.terminate()
                    try:
                        process.wait(timeout=3)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait(timeout=3)
            else:
                result["status"] = "exited_early"
            result["return_code"] = process.returncode
            result["elapsed_seconds"] = round(time.monotonic() - started, 2)
    except (OSError, subprocess.SubprocessError) as exc:
        result.update(status="launch_error", error=f"{type(exc).__name__}: {exc}")
        if process is not None and process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=3)
    finally:
        if pad is not None:
            try:
                pad.close()
            except Exception:
                pass
        video_rc = finish_capture(video_recorder, timeout=20)
        audio_rc = finish_capture(audio_recorder, timeout=20)
        result["video_capture_exit_code"] = video_rc
        result["audio_capture_exit_code"] = audio_rc
        result["display_video"] = str(video_file) if video_file.exists() else None
        result["display_screenshot"] = str(screenshot) if screenshot.exists() else None
        result["audio_capture"] = str(audio_file) if audio_file.exists() else None
        result["audio_rms"] = wav_rms(audio_file)
        result["emulator_log"] = str(xenia_log) if xenia_log.exists() else None
        result["host_log"] = str(host_log) if host_log.exists() else None

    log_parts: list[str] = []
    for path in (guest_log, xenia_log, host_log):
        if path.is_file():
            log_parts.append(path.read_text(encoding="utf-8", errors="replace"))
    guest_text = (
        guest_log.read_text(encoding="utf-8", errors="replace")
        if guest_log.is_file() else ""
    )
    # Xenia's cache: device is writable even when game: (the mounted title
    # image) is read-only. XSDK falls back to cache:<title>.log, which is more
    # reliable in Xenia than the optional UDP net_log path.
    cache_root = os.environ.get("XENIA_GUEST_CACHE_DIR")
    guest_file_log = Path(cache_root) / f"{xex.stem}.log" if cache_root else None
    guest_file_text = ""
    if guest_file_log is not None and guest_file_log.is_file():
        try:
            guest_file_text = guest_file_log.read_text(encoding="utf-8", errors="replace")
            result["guest_file_log"] = str(guest_file_log)
        except OSError as exc:
            result["guest_file_log_error"] = str(exc)
    text = "\n".join(log_parts + ([guest_file_text] if guest_file_text else []))
    result["guest_log_lines"] = len(guest_text.splitlines())
    result["guest_file_log_lines"] = len(guest_file_text.splitlines())
    result["audio_non_silent"] = bool(result.get("audio_rms") and result["audio_rms"] > 100.0)
    result["probe_markers"] = {
        "box2d": "OpenWheelsXboxProbe: Box2D floor test PASS" in text,
        "xenos_render_target": "OpenWheelsXboxProbe: Xenos colour render target PASS" in text,
        "faudio_pcm": "OpenWheelsXboxProbe: FAudio stereo PCM tone PASS" in text,
    }
    if label == "runtime":
        result["runtime_markers"] = {
            "box2d": "OpenWheelsXboxRuntimeProbe: Box2D floor test PASS" in text,
            "storage_read_write": "OpenWheelsXboxRuntimeProbe: storage read/write PASS" in text,
            "faudio_pcm": "OpenWheelsXboxRuntimeProbe: FAudio stereo PCM tone PASS" in text,
            "controller_connected": "OpenWheelsXboxRuntimeProbe: controller connected on port 0" in text,
            "controller_a": "OpenWheelsXboxRuntimeProbe: controller A pressed" in text,
            "controller_back": "OpenWheelsXboxRuntimeProbe: controller BACK received" in text,
            "checks_complete": "OpenWheelsXboxRuntimeProbe: checks PASS" in text,
        }
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xenia", required=True, type=Path)
    parser.add_argument("--probe", required=True, type=Path)
    parser.add_argument("--runtime-probe", type=Path,
                        help="non-graphics XEX for Box2D, storage, audio and input checks")
    parser.add_argument("--runtime-probe-seconds", type=int, default=18)
    parser.add_argument("--game", type=Path,
                        help="optional full-game XEX; omitted for diagnostics-only CI")
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--seconds", type=int, default=32)
    args = parser.parse_args()

    args.output.mkdir(parents=True, exist_ok=True)
    guest_logs = GuestLogReceiver(args.output)
    result: dict[str, Any] = {
        "emulator_distribution": "upstream Xenia Canary native Linux AppImage",
        "xenia_path": str(args.xenia.resolve()),
        "xenia_version": os.environ.get("XENIA_CANARY_VERSION", "unknown"),
        "display": os.environ.get("DISPLAY", ":99"),
        "audio_sink": os.environ.get("PULSE_SINK", "xenia_sink"),
        "vulkan_icd": os.environ.get("VK_ICD_FILENAMES", "default"),
        "caveat": (
            "Xvfb and PulseAudio null sink are virtual host devices; "
            "Mesa lavapipe is software Vulkan, not a physical GPU. "
            "Process survival is not proof of playable gameplay."
        ),
        "titles": [],
    }

    if not args.xenia.is_file():
        result["status"] = "emulator_missing"
        result["error"] = f"Xenia Canary executable missing: {args.xenia}"
        write_json(args.output / "xenia-result.json", result)
        print(json.dumps(result, indent=2))
        return 2

    runtime_result = None
    if args.runtime_probe is not None:
        runtime_result = run_title(
            "runtime", args.runtime_probe, args.xenia, args.output,
            args.runtime_probe_seconds,
            os.environ.get("DISPLAY", ":99"),
            os.environ.get("XENIA_AUDIO_MONITOR", "xenia_sink.monitor"),
            guest_logs,
        )
        result["titles"].append(runtime_result)

    probe_result = run_title(
        "probe", args.probe, args.xenia, args.output, args.seconds,
        os.environ.get("DISPLAY", ":99"),
        os.environ.get("XENIA_AUDIO_MONITOR", "xenia_sink.monitor"),
        guest_logs,
    )
    result["titles"].append(probe_result)

    # Full-game launches are opt-in only. CI omits --game and exercises the
    # independent runtime and Xenos diagnostic titles without entering gameplay.
    if args.game is not None:
        game_seconds = max(12, args.seconds // 2)
        game_result = run_title(
            "game", args.game, args.xenia, args.output, game_seconds,
            os.environ.get("DISPLAY", ":99"),
            os.environ.get("XENIA_AUDIO_MONITOR", "xenia_sink.monitor"),
            guest_logs,
        )
        result["titles"].append(game_result)
        result["game_test"] = "launched"
    else:
        result["game_test"] = "not_requested"

    probe_observed = all(probe_result.get("probe_markers", {}).values())
    runtime_markers = runtime_result.get("runtime_markers", {}) if runtime_result else {}
    runtime_checks_passed = bool(
        runtime_result is not None and
        all(runtime_markers.get(key, False) for key in
            ("box2d", "storage_read_write", "faudio_pcm", "checks_complete")) and
        runtime_result.get("audio_non_silent", False)
    )
    result["runtime_checks_passed"] = runtime_checks_passed
    result["runtime_controller_input_observed"] = bool(
        runtime_markers.get("controller_a") or runtime_markers.get("controller_back")
    )
    result["xenos_probe_passed"] = bool(
        probe_result.get("return_code") == 0 and probe_observed
    )

    title_statuses = [title.get("status") for title in result["titles"]]
    if all(status in ("launch_error", "missing_xex") for status in title_statuses):
        result["status"] = "launch_failed"
    elif runtime_checks_passed and not result["xenos_probe_passed"]:
        result["status"] = "runtime_preflight_passed_xenos_gpu_unverified"
    elif result["xenos_probe_passed"]:
        result["status"] = "xenos_probe_passed"
    elif any(status in ("launch_error", "missing_xex") for status in title_statuses):
        result["status"] = "partially_launched"
    else:
        result["status"] = "no_successful_checks_observed"
    result["probe_guest_log_observed"] = probe_observed
    result["interpretation"] = (
        "XSDK guest logs are captured through a loopback-only UDP receiver. "
        "Runtime checks require explicit guest PASS markers plus non-silent audio; "
        "process survival alone is not a pass."
    )
    guest_logs.close()
    write_json(args.output / "xenia-result.json", result)
    print(json.dumps(result, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
