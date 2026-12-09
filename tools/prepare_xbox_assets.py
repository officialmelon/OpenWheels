#!/usr/bin/env python3
"""Stage a user's OpenWheels assets for the XSDK Xbox audio backend.

The Xenon FAudio build decodes Ogg Vorbis. Original game code may request MP3
music paths, so this tool transcodes those files to same-stem OGG files. The
Xbox FileUtils adapter maps missing .mp3 paths to the staged .ogg counterpart.
Other assets are copied without modification. No game assets are bundled in
the repository.
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path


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

        if item.suffix.lower() == ".mp3":
            ogg_target = target.with_suffix(".ogg")
            command = [
                ffmpeg,
                "-nostdin",
                "-hide_banner",
                "-loglevel", "error",
                "-y",
                "-i", str(item),
                "-vn",
                "-c:a", "libvorbis",
                "-q:a", "5",
                str(ogg_target),
            ]
            subprocess.run(command, check=True)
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
        print(f"ffmpeg failed while converting an MP3 asset: {exc}", file=sys.stderr)
        return 3
    except (OSError, ValueError) as exc:
        print(f"asset staging failed: {exc}", file=sys.stderr)
        return 2

    print(f"staged {copied} files and converted {converted} MP3 tracks to OGG")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
