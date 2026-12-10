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

from tools.prepare_xbox_assets import stage_assets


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
