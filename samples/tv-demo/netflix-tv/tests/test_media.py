# SPDX-License-Identifier: Apache-2.0
"""Offline checks for the host downloader. No site access or real media required."""
import hashlib
import io
import os
from pathlib import Path
import runpy
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[1] / "download-media.py"


class MediaTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.cache = self.root / "cache"
        self.stage = self.root / "stage"
        self.media = runpy.run_path(str(SCRIPT))["main"].__globals__
        self.responses = {}
        for row in self.media["SOURCES"]:
            for key in self.media["FILES"]:
                source = row[key]
                url = source["url"]
                if "filename" in source:
                    video_id = url.rstrip("/").split("/")[-1]
                    mp4 = f"https://imdb-video.media-imdb.com/{video_id}/{source['filename']}"
                    self.responses[url] = f'<video src="{mp4}?k=1&amp;t=2">'.encode()
                    url = mp4 + "?k=1&t=2"
                payload = (row["id"] + key).encode()
                self.responses[url] = payload
                source["sha256"] = hashlib.sha256(payload).hexdigest()
        self.hits = []

        def request(url):
            self.hits.append(url)
            return io.BytesIO(self.responses[url])

        self.media["request"] = request
        self.media["preview"] = lambda src, dest: dest.write_bytes(src.read_bytes() + b"clip")
        self.generated = 0
        self.media["generate_art"] = self.generate_art
        self.wides = []

        def wide(src, dest):
            self.wides.append(src.name)
            dest.write_bytes(src.read_bytes() + b"-tv")

        self.encode_tv_wide = self.media["encode_tv_wide"]
        self.media["encode_tv_wide"] = wide

    def generate_art(self, root, art):
        self.generated += 1
        art.mkdir()
        (art / "art.tsv").write_text("".join(f"{i}\ttest\t300\t80\n" for i in range(12, 204)))
        for i in range(12, 204):
            for role in ("poster", "wide", "logo"):
                name = f"{i}-{role}.webp"
                data = b"WEBP" + name.encode()
                (art / name).write_bytes(b"RIFF" + len(data).to_bytes(4, "little") + data)

    def invoke(self, *args):
        with patch.object(sys, "argv", [str(SCRIPT), "--output", str(self.cache), *map(str, args)]):
            self.media["main"]()

    def test_cache_and_staging(self):
        self.invoke("--base-only")
        self.assertEqual(self.generated, 0)
        self.assertEqual(len(self.hits), 53)
        self.hits.clear()
        (self.cache / "unrelated.mp4").write_bytes(b"not part of the catalog")
        self.invoke("--base-only", "--check", "--stage", self.stage)
        self.assertEqual(self.hits, [])
        sums = (self.stage / "SHA256SUMS").read_text().splitlines()
        self.assertEqual(len(sums), 61)
        self.assertEqual(len(list(self.stage.iterdir())), 62)
        self.assertFalse((self.stage / "unrelated.mp4").exists())
        for line in sums:
            digest, name = line.split()
            self.assertEqual(digest, self.media["digest"](self.stage / name))

    def test_staging_generated_art_only(self):
        self.invoke()
        art = self.cache / "samples"
        self.hits.clear()
        self.invoke()
        self.assertEqual(self.generated, 1)
        (art / "home.har").write_text("not part of the workload")
        (art / "12-poster.webp").unlink()
        with self.assertRaisesRegex(ValueError, "Missing sample artwork"):
            self.invoke("--check", "--stage", self.stage)
        self.assertFalse(self.stage.exists())
        self.invoke()
        self.assertEqual(self.generated, 2)
        self.assertFalse(self.hits)
        self.assertTrue((art / "home.har").exists())
        logo = art / "12-logo.webp"
        good = logo.read_bytes()
        logo.write_bytes(good[:-1] + b"?")
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            self.invoke("--check")
        self.invoke()
        self.assertEqual(logo.read_bytes(), good)
        self.invoke("--check", "--stage", self.stage)
        self.assertEqual(len((self.stage / "SHA256SUMS").read_text().splitlines()), 842)
        self.assertEqual(len(list((self.stage / "samples").glob("*.webp"))), 576)
        self.assertEqual(len(list((self.stage / "tv-wide").rglob("*-wide.webp"))), 204)
        self.assertFalse((self.stage / "samples/home.har").exists())

    def test_wide_upgrade_repair_and_source_preservation(self):
        self.invoke()
        self.assertEqual(len(self.wides), 204)
        self.wides.clear()
        self.hits.clear()
        original = self.cache / "samples/12-wide.webp"
        source = original.read_bytes()
        path = self.cache / "tv-wide/samples/12-wide.webp"
        path.write_bytes(b"damaged")
        with self.assertRaisesRegex(ValueError, "12-wide.webp"):
            self.invoke("--check")
        self.invoke("--offline")
        self.assertEqual(self.wides, [original.name])
        self.assertEqual(original.read_bytes(), source)
        self.assertEqual(path.read_bytes(), source + b"-tv")
        shutil.rmtree(self.cache / "tv-wide")
        (self.cache / ".tv-wide.sha256").unlink()
        self.wides.clear()
        self.invoke("--offline")
        self.assertEqual(len(self.wides), 204)
        self.assertFalse(self.hits)

    def test_wide_encoder(self):
        from PIL import Image
        source, target = self.root / "original.webp", self.root / "tv.webp"
        image = Image.new("RGB", (1279, 585), "green")
        image.paste("red", (0, 0, 75, 585))
        image.paste("red", (1204, 0, 1279, 585))
        image.save(source, lossless=True)
        self.encode_tv_wide(source, target)
        with Image.open(target) as output:
            self.assertEqual(output.size, (957, 504))
            self.assertEqual(output.format, "WEBP")
            self.assertLess(output.getextrema()[0][1], 15)  # Red edges were cropped.

    def test_astc_offline_cache_and_package(self):
        self.invoke()
        self.hits.clear()
        conversions = []

        def encode(source, target, block):
            conversions.append((source.name, block))
            target.write_bytes(source.read_bytes() + bytes([block]))

        with patch.dict(self.media, encode_astc=encode):
            self.invoke("--offline", "--astc")
            self.assertEqual(len(conversions), 614)
            for name, block in conversions:
                self.assertEqual(block, 8 if name.endswith("-wide.webp") else 6 if name.endswith("-poster.webp") else 4)
            conversions.clear()
            self.invoke("--check", "--astc")
            self.assertFalse(conversions)
            other = self.cache / "astc" / "unrelated.astc"
            other.write_bytes(b"not part of this package")
            path = self.cache / "astc/samples/12-poster.astc"
            path.write_bytes(b"damaged")
            with self.assertRaisesRegex(ValueError, "12-poster.astc"):
                self.invoke("--check", "--astc")
            self.invoke("--offline", "--astc", "--stage", self.stage)
            self.assertEqual(conversions, [("12-poster.webp", 6)])
            self.assertFalse(self.hits)
            self.assertTrue((self.stage / "samples/12-poster.webp").exists())
            self.assertEqual(len(list(self.stage.rglob("*.astc"))), 614)
            self.assertEqual(len((self.stage / "SHA256SUMS").read_text().splitlines()), 1456)
            self.assertFalse((self.stage / "astc/unrelated.astc").exists())
            self.assertFalse((self.stage / ".astc.sha256").exists())
            tv = Path("astc/tv-wide/samples/12-wide.astc")
            high = Path("astc/samples/12-wide.astc")
            self.assertTrue((self.stage / tv).read_bytes().endswith(b"-tv\x08"))
            self.assertFalse((self.stage / high).exists())
            conversions.clear()
            both = self.root / "both"
            self.invoke("--offline", "--astc", "--high-res", "--stage", both)
            self.assertEqual(len(conversions), 204)
            self.assertTrue(all(block == 6 and name.endswith("-wide.webp") for name, block in conversions))
            self.assertEqual(len((both / "SHA256SUMS").read_text().splitlines()), 1660)
            self.assertTrue((both / high).read_bytes().endswith(b"\x06"))
            self.assertEqual((both / tv).read_bytes(), (self.stage / tv).read_bytes())
            conversions.clear()
            self.invoke("--offline", "--astc")
            self.invoke("--check", "--astc", "--high-res")
            self.assertFalse(conversions)
            self.invoke("--check")

    @unittest.skipUnless(shutil.which(os.getenv("ASTCENC", "astcenc")), "requires astcenc")
    def test_astc_encoder(self):
        from PIL import Image
        for block in (4, 6, 8):
            source = self.root / "logo.webp"
            target = self.root / "logo.astc"
            Image.new("RGBA", (31, 17), (255, 128, 0, 120)).save(source)
            self.media["encode_astc"](source, target, block)
            self.assertEqual(target.read_bytes()[:7], b"\x13\xab\xa1\x5c" + bytes([block, block, 1]))
            self.assertEqual(target.stat().st_size, 16 + 16 * {4: 8 * 5, 6: 6 * 3, 8: 4 * 3}[block])

    def test_temporary_failure_retries(self):
        asset = self.media["SOURCES"][0]["poster"]
        request = self.media["request"]
        with patch.dict(self.media, request=unittest.mock.Mock(side_effect=[
                TimeoutError(), request(asset["url"])])), patch("time.sleep") as sleep:
            self.media["fetch"](asset, self.root / "poster.webp")
            sleep.assert_called_once_with(1)

    def test_failed_download_and_repair(self):
        self.invoke()
        self.hits.clear()
        row = self.media["SOURCES"][0]
        path = self.cache / (row["id"] + "-wide.webp")
        path.write_bytes(b"incomplete")
        with self.assertRaisesRegex(ValueError, path.name):
            self.invoke("--check", "--stage", self.stage)
        self.assertFalse(self.stage.exists())
        self.assertFalse(self.hits)
        url = row["wide"]["url"]
        with patch.dict(self.responses, {url: b"<html>unavailable</html>"}):
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                self.invoke()
        self.assertEqual(path.read_bytes(), b"incomplete")
        self.invoke()
        self.assertEqual(self.hits, [url, url])

    def test_imdb_scope(self):
        parse = self.media["imdb_mp4"]
        base = "https://imdb-video.media-imdb.com/vi123/clip.mp4"
        page = r'{"url":"' + base + r'?k=1\u0026t=2"}'
        self.assertEqual(parse(page, "vi123", "clip.mp4"), base + "?k=1&t=2")
        for bad in (page.replace("vi123", "vi321"), page.replace("clip", "other"),
                    page.replace("media-imdb.com", "example.org")):
            with self.assertRaises(ValueError):
                parse(bad, "vi123", "clip.mp4")

    def test_no_git_or_custom_catalog_overwrite(self):
        self.cache.mkdir()
        (self.cache / ".git").write_text("gitdir: worktree")
        with self.assertRaisesRegex(ValueError, "outside Git"):
            self.invoke()
        (self.cache / ".git").unlink()
        (self.cache / "titles.tsv").write_text("user catalog")
        with self.assertRaisesRegex(ValueError, "preserving custom"):
            self.invoke()
        self.assertFalse(self.hits)


if __name__ == "__main__":
    unittest.main()
