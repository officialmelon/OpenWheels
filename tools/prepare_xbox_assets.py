#!/usr/bin/env python3
"""Stage a user's OpenWheels assets for the XSDK Xbox audio backend.

The Xenon FAudio build decodes mono/stereo Ogg Vorbis. This tool transcodes
common source audio formats to same-stem OGG files; the Xbox FileUtils adapter
maps original audio paths to those staged files. Other assets are copied
without modification. No game assets are bundled in the repository.
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path


AUDIO_SOURCE_EXTENSIONS = {".mp3", ".wav", ".flac", ".m4a", ".aac", ".wma"}


def stage_assets(source: Path, destination: Path, ffmpeg: str) -> tuple[int, int]:
    source = source.resolve()
    destination = destination.resolve()

    if not source.is_dir():
        raise FileNotFoundError(f"asset source directory does not exist: {source}")
    if source == destination or source in destination.parents:
        raise ValueError("destination must not be the same as, or inside, the source directory")

    destination.mkdir(parents=True, exist_ok=True)
    copied = 0
    converted = 0

    for item in sorted(source.rglob("*")):
        if not item.is_file():
            continue

        relative = item.relative_to(source)
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)

        if item.suffix.lower() in AUDIO_SOURCE_EXTENSIONS:
            ogg_target = target.with_suffix(".ogg")
            command = [
                ffmpeg,
                "-nostdin",
                "-hide_banner",
                "-loglevel", "error",
                "-y",
                "-i", str(item),
                "-vn",
                # The Xbox FAudio path currently decodes mono/stereo Vorbis.
                "-ac", "2",
                "-c:a", "libvorbis",
                "-q:a", "5",
                str(ogg_target),
            ]
            try:
                subprocess.run(command, check=True)
            except FileNotFoundError as exc:
                raise RuntimeError(f"ffmpeg executable not found: {ffmpeg}") from exc
            converted += 1
            continue

        shutil.copy2(item, target)
        copied += 1

    return copied, converted


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True,
                        help="user-provided OpenWheels/Happy Wheels assets directory")
    parser.add_argument("--destination", type=Path, required=True,
                        help="output directory to place beside the Xbox XEX")
    parser.add_argument("--ffmpeg", default="ffmpeg",
                        help="ffmpeg executable (default: ffmpeg on PATH)")
    args = parser.parse_args()

    try:
        copied, converted = stage_assets(args.source, args.destination, args.ffmpeg)
    except FileNotFoundError as exc:
        print(f"asset staging failed: {exc}", file=sys.stderr)
        return 2
    except subprocess.CalledProcessError as exc:
        print(f"ffmpeg failed while converting an audio asset: {exc}", file=sys.stderr)
        return 3
    except (OSError, ValueError, RuntimeError) as exc:
        print(f"asset staging failed: {exc}", file=sys.stderr)
        return 2

    print(f"staged {copied} files and converted {converted} audio files to OGG")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
