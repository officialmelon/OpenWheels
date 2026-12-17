#!/usr/bin/env python3
"""Stage a user's OpenWheels assets for the XSDK Xbox audio backend.

The Xenon FAudio build decodes mono/stereo Ogg Vorbis. This tool transcodes
common source audio formats to same-stem OGG files; the Xbox FileUtils adapter
maps original audio paths to those staged files. It can also generate the
runtime sound-name and long-text tables from the user's own libMyGame.so.
No proprietary game assets or binaries are bundled in the repository.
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


def generate_flash_art(
    game_swf: Path,
    destination: Path,
    ffdec: Path | None = None,
    java: str | None = None,
) -> None:
    """Extract browser NPC/item sprites from a user-supplied decrypted game SWF."""
    game_swf = game_swf.resolve()
    destination = destination.resolve()
    if not game_swf.is_file():
        raise FileNotFoundError(f"browser game SWF does not exist: {game_swf}")

    tools_directory = Path(__file__).resolve().parent
    extractor = tools_directory / "assets" / "extract_flash_items.py"
    if not extractor.is_file():
        raise FileNotFoundError(f"Flash art extractor does not exist: {extractor}")

    # The Xbox FileUtils root is game:/assets/, so this creates assets/generated/flash/.
    command = [
        sys.executable, str(extractor),
        "--swf", str(game_swf),
        "--out", str(destination / "generated"),
    ]
    if ffdec is not None:
        command.extend(["--ffdec", str(ffdec.resolve())])
    if java is not None:
        command.extend(["--java", java])
    subprocess.run(command, check=True)


def generate_runtime_tables(game_library: Path, destination: Path, ios_binary: Path | None = None) -> None:
    """Generate soundlist.tsv and gametext.tsv beside the staged assets."""
    game_library = game_library.resolve()
    destination = destination.resolve()
    if not game_library.is_file():
        raise FileNotFoundError(f"game library does not exist: {game_library}")

    tools_directory = Path(__file__).resolve().parent
    soundlist_script = tools_directory / "re" / "extract_soundlist.py"
    gametext_script = tools_directory / "re" / "extract_gametext.py"
    destination.mkdir(parents=True, exist_ok=True)

    subprocess.run([
        sys.executable, str(soundlist_script),
        "--so", str(game_library),
        "--out", str(destination / "soundlist.tsv"),
    ], check=True)

    command = [
        sys.executable, str(gametext_script),
        "--so", str(game_library),
        "--out", str(destination / "gametext.tsv"),
    ]
    if ios_binary is not None:
        ios_binary = ios_binary.resolve()
        if not ios_binary.is_file():
            raise FileNotFoundError(f"iOS game binary does not exist: {ios_binary}")
        command.extend(["--ios", str(ios_binary)])
    subprocess.run(command, check=True)


def require_runtime_tables(
    game_library: Path | None,
    source: Path,
    destination: Path,
    allow_missing: bool,
) -> None:
    """Require runtime tables unless they are supplied or generated for staging."""
    if game_library is not None or allow_missing:
        return

    required = ("soundlist.tsv", "gametext.tsv")
    missing = [
        name for name in required
        if not (source / name).is_file() and not (destination / name).is_file()
    ]
    if missing:
        raise ValueError(
            "playable Xbox packages require soundlist.tsv and gametext.tsv; "
            f"missing {', '.join(missing)} from --source/--destination. "
            "Supply the existing tables or pass --game-lib to generate them; "
            "use --allow-missing-runtime-tables only for diagnostic staging"
        )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True,
                        help="user-provided OpenWheels/Happy Wheels assets directory")
    parser.add_argument("--destination", type=Path, required=True,
                        help="output directory to place beside the Xbox XEX")
    parser.add_argument("--ffmpeg", default="ffmpeg",
                        help="ffmpeg executable (default: ffmpeg on PATH)")
    parser.add_argument("--game-lib", type=Path,
                        help="user-owned Android arm64 libMyGame.so; generates soundlist.tsv and gametext.tsv")
    parser.add_argument("--flash-swf", type=Path,
                        help="user-owned decrypted game_e_v1_87_g.dec.swf; extracts detailed browser NPC/item art")
    parser.add_argument("--ffdec", type=Path,
                        help="FFDec directory containing lib/ffdec_lib.jar (used with --flash-swf)")
    parser.add_argument("--java",
                        help="Java executable for FFDec (used with --flash-swf)")
    parser.add_argument("--ios-binary", type=Path,
                        help="optional user-owned iOS game binary for OW_IOSTEXT entries")
    parser.add_argument(
        "--allow-missing-runtime-tables",
        action="store_true",
        help="allow an incomplete diagnostic asset tree without soundlist.tsv/gametext.tsv",
    )
    args = parser.parse_args()

    if args.ios_binary is not None and args.game_lib is None:
        parser.error("--ios-binary requires --game-lib")
    if args.flash_swf is None and (args.ffdec is not None or args.java is not None):
        parser.error("--ffdec and --java require --flash-swf")

    try:
        require_runtime_tables(
            args.game_lib, args.source, args.destination,
            args.allow_missing_runtime_tables,
        )
        copied, converted = stage_assets(args.source, args.destination, args.ffmpeg)
        print(f"staged {copied} files and converted {converted} audio files to OGG")
        if args.flash_swf is not None:
            generate_flash_art(args.flash_swf, args.destination, args.ffdec, args.java)
        elif not (args.destination / "generated" / "flash" / "index.tsv").is_file():
            print(
                "note: generated/flash/index.tsv is absent; browser NPCs/items will use "
                "simple shape fallbacks. Pass --flash-swf to stage the detailed art.",
                file=sys.stderr,
            )
        if args.game_lib is not None:
            generate_runtime_tables(args.game_lib, args.destination, args.ios_binary)
        elif all((args.destination / name).is_file() for name in ("soundlist.tsv", "gametext.tsv")):
            print("using the supplied soundlist.tsv and gametext.tsv")
        else:
            print(
                "warning: soundlist.tsv and gametext.tsv were intentionally not generated; "
                "this output is not a playable game package",
                file=sys.stderr,
            )
    except FileNotFoundError as exc:
        print(f"asset staging failed: {exc}", file=sys.stderr)
        return 2
    except subprocess.CalledProcessError as exc:
        print(f"asset conversion/table/Flash-art generation failed: {exc}", file=sys.stderr)
        return 3
    except (OSError, ValueError, RuntimeError) as exc:
        print(f"asset staging failed: {exc}", file=sys.stderr)
        return 2

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
