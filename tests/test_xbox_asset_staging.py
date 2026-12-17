#!/usr/bin/env python3
"""Regression tests for the Xbox asset staging/conversion helper."""
from __future__ import annotations

import math
import shutil
import struct
import tempfile
import unittest
import wave
from pathlib import Path
import sys

REPOSITORY_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPOSITORY_ROOT))

from unittest.mock import patch

from tools.prepare_xbox_assets import (
    generate_flash_art,
    generate_runtime_tables,
    require_runtime_tables,
    stage_assets,
)


def write_test_wav(path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    sample_rate = 22050
    samples = [
        int(12000 * math.sin(2.0 * math.pi * 440.0 * i / sample_rate))
        for i in range(sample_rate // 5)
    ]
    with wave.open(str(path), "wb") as output:
        output.setnchannels(1)
        output.setsampwidth(2)
        output.setframerate(sample_rate)
        output.writeframes(b"".join(struct.pack("<h", sample) for sample in samples))


class XboxAssetStagingTests(unittest.TestCase):
    def test_playable_package_requires_runtime_tables_or_game_library(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ow-xbox-tables-") as temporary:
            root = Path(temporary)
            with self.assertRaisesRegex(ValueError, "soundlist.tsv and gametext.tsv"):
                require_runtime_tables(None, root / "source", root / "staged", False)

    def test_supplied_runtime_tables_satisfy_staging_requirement(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ow-xbox-tables-") as temporary:
            root = Path(temporary)
            source = root / "source"
            destination = root / "staged"
            source.mkdir()
            (source / "soundlist.tsv").write_text("0\tbutton\tbutton\n", encoding="utf-8")
            (source / "gametext.tsv").write_text("start\tStart\n", encoding="utf-8")
            require_runtime_tables(None, source, destination, False)

    def test_existing_destination_runtime_tables_satisfy_requirement(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ow-xbox-tables-") as temporary:
            root = Path(temporary)
            source = root / "source"
            destination = root / "staged"
            destination.mkdir()
            (destination / "soundlist.tsv").write_text("0\tbutton\tbutton\n", encoding="utf-8")
            (destination / "gametext.tsv").write_text("start\tStart\n", encoding="utf-8")
            require_runtime_tables(None, source, destination, False)

    def test_diagnostic_staging_may_explicitly_omit_runtime_tables(self) -> None:
        require_runtime_tables(None, Path("missing-source"), Path("missing-destination"), True)

    def test_game_library_satisfies_runtime_table_requirement(self) -> None:
        require_runtime_tables(
            Path("/user/provided/libMyGame.so"), Path("missing-source"),
            Path("missing-destination"), False,
        )

    def test_copies_assets_and_converts_audio_to_ogg(self) -> None:
        ffmpeg = shutil.which("ffmpeg")
        if ffmpeg is None:
            self.skipTest("ffmpeg is not installed")

        with tempfile.TemporaryDirectory(prefix="ow-xbox-assets-") as temporary:
            root = Path(temporary)
            source = root / "source"
            destination = root / "staged"
            config = source / "levels" / "level.json"
            config.parent.mkdir(parents=True)
            config.write_text('{"name":"synthetic test"}', encoding="utf-8")
            write_test_wav(source / "audio" / "impact.wav")

            copied, converted = stage_assets(source, destination, ffmpeg)

            self.assertEqual((copied, converted), (1, 1))
            self.assertEqual(
                (destination / "levels" / "level.json").read_bytes(),
                config.read_bytes(),
            )
            ogg = destination / "audio" / "impact.ogg"
            self.assertTrue(ogg.is_file())
            self.assertGreater(ogg.stat().st_size, 0)
            self.assertEqual(ogg.read_bytes()[:4], b"OggS")
            self.assertFalse((destination / "audio" / "impact.wav").exists())


    def test_generates_runtime_tables_from_user_game_library(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ow-xbox-tables-") as temporary:
            root = Path(temporary)
            game_library = root / "libMyGame.so"
            game_library.write_bytes(b"synthetic game library")
            destination = root / "assets"

            with patch("tools.prepare_xbox_assets.subprocess.run") as run:
                generate_runtime_tables(game_library, destination)

            self.assertEqual(run.call_count, 2)
            sound_command = run.call_args_list[0].args[0]
            text_command = run.call_args_list[1].args[0]
            self.assertIn("extract_soundlist.py", sound_command[1])
            self.assertIn(str(destination / "soundlist.tsv"), sound_command)
            self.assertIn("extract_gametext.py", text_command[1])
            self.assertIn(str(destination / "gametext.tsv"), text_command)
            self.assertTrue(all(call.kwargs.get("check") for call in run.call_args_list))

    def test_extracts_flash_npc_and_item_art_from_user_swf(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ow-xbox-flash-art-") as temporary:
            root = Path(temporary)
            swf = root / "game_e_v1_87_g.dec.swf"
            swf.write_bytes(b"synthetic SWF")
            ffdec = root / "ffdec"
            destination = root / "assets"

            with patch("tools.prepare_xbox_assets.subprocess.run") as run:
                generate_flash_art(swf, destination, ffdec, "/usr/bin/java")

            self.assertEqual(run.call_count, 1)
            command = run.call_args.args[0]
            self.assertIn("extract_flash_items.py", command[1])
            self.assertIn("--swf", command)
            self.assertIn(str(swf.resolve()), command)
            self.assertIn("--ffdec", command)
            self.assertIn(str(ffdec.resolve()), command)
            self.assertIn("--java", command)
            self.assertIn("/usr/bin/java", command)
            self.assertIn(str((destination / "generated").resolve()), command)
            self.assertTrue(run.call_args.kwargs.get("check"))

    def test_rejects_missing_flash_swf_for_art_extraction(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ow-xbox-flash-art-") as temporary:
            root = Path(temporary)
            with self.assertRaisesRegex(FileNotFoundError, "browser game SWF does not exist"):
                generate_flash_art(root / "missing.swf", root / "assets")

    def test_rejects_missing_game_library_for_runtime_tables(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ow-xbox-tables-") as temporary:
            root = Path(temporary)
            with self.assertRaisesRegex(FileNotFoundError, "game library does not exist"):
                generate_runtime_tables(root / "missing.so", root / "assets")


    def test_rejects_destination_inside_source(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ow-xbox-assets-") as temporary:
            source = Path(temporary) / "source"
            source.mkdir()
            with self.assertRaisesRegex(ValueError, "inside, the source"):
                stage_assets(source, source / "staged", "ffmpeg")

    def test_reports_missing_ffmpeg(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ow-xbox-assets-") as temporary:
            root = Path(temporary)
            source = root / "source"
            write_test_wav(source / "audio" / "missing-tool.wav")
            with self.assertRaisesRegex(RuntimeError, "ffmpeg executable not found"):
                stage_assets(source, root / "staged", "ow-ffmpeg-does-not-exist")


if __name__ == "__main__":
    unittest.main(verbosity=2)
