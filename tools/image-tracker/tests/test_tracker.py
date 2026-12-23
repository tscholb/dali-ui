import base64
import csv
import io
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import dalitrace as dt
from assets import Catalog, astc, inspect


def png(mode="RGBA", color=(60, 75, 230, 255)):
    data = io.BytesIO()
    Image.new(mode, (128, 60), color).save(data, "PNG")
    return data.getvalue()


def event(op, slot=1, pid=12, path="/opt/demo/a.png", extra=""):
    prefix = f"I/DALI ( {pid}): [ImageTracker] v=1 event={op} key={dt.key(path)} "
    return prefix + f"id={slot} name=a.png source=local size=128x60 " + extra


def upload(**options):
    return event("upload", extra="format=13 bytes=30720 planes=1", **options)


def profile_row(name="/opt/tv/screen.png", hint=1000):
    return f"ERROR: |    1 | {hint} | {name:>75} |  128 x   60 |   4 |      0.029 |"


class Events(unittest.TestCase):
    def test_cache_joins_across_views_and_sizes(self):
        lines = [event("request", extra="cached=0 forced=0"), upload(),
                 event("request", extra="cached=1 forced=0"),
                 event("request", extra="cached=1 forced=1"), upload(),
                 upload(slot=5), event("evict"), event("layout", extra="size=64x30")]
        proc = dt.parse(lines)["12"]
        row = proc.finish()[0]
        self.assertEqual((row.requests, row.cached, row.forced), (3, 1, 1))
        self.assertEqual((row.simultaneous, row.peak, row.current), (2, 61440, 30720))
        self.assertEqual((proc.live, proc.peak), (30720, 61440))
        self.assertEqual(row.layout, (64, 30))
        test = Catalog(False, None).combine([row], 8, 1)[0]
        self.assertEqual(test["astc_bytes"], 2048)
        self.assertEqual(test["resize_save"], 23040)

    def test_pid_and_slot_reuse(self):
        lines = [upload(pid=3), upload(), event("evict"), upload(path="/b.png"), event("evict")]
        p = dt.parse(lines, 12)
        self.assertEqual(list(p.keys()), ["12"])
        self.assertEqual(p["12"].live, 30720)
        self.assertEqual(p["12"].unmatched, 1)
        self.assertEqual(len(p["12"].finish()), 2)
        self.assertEqual(dt.parse(lines)["3"].live, 30720)

    def test_canceled_no_upload(self):
        p = dt.parse([event("request", extra="cached=0 forced=0"), event("evict")])["12"]
        self.assertEqual(p.unmatched, 0)
        self.assertEqual(p.finish()[0].evictions, 1)

    def test_rejected_planes_are_not_counted(self):
        p = dt.parse([event("rejected", extra="format=2 bytes=11520 planes=3")])["12"]
        self.assertEqual((p.errors, p.peak, p.live), (0, 0, 0))
        self.assertEqual(p.finish()[0].rejected, 1)

    def test_malformed_and_yuv(self):
        lines = [event("upload"), event("upload", extra="format=2 bytes=11520 planes=3")]
        p = dt.parse(lines)["12"]
        self.assertEqual(p.errors, 1)
        row = Catalog(False, None).combine(p.finish(), 8, 1)[0]
        self.assertEqual(row["peak"], 11520)
        self.assertNotIn("astc_save", row)

    def test_profiler_counts_only_complete_tables_and_image_types(self):
        marker = "## DALI_TEXTURE_MEMORY_PROFILER"
        sample = [marker, profile_row(), profile_row(hint=2000), " >> textureCount     : 2"]
        lines = sample * 2 + [marker, profile_row(), " >> textureCount : 9",
                              marker, " >> textureCount : 0"]
        p = dt.parse(lines)["-"]
        row, = p.finish()
        self.assertEqual((p.snapshots, p.errors), (3, 1))
        self.assertEqual((row.peak, row.current), (30720, 0))
        self.assertEqual(row.source, "local")

    def test_truncated_never_guesses_origin(self):
        lines = ["## DALI_TEXTURE_MEMORY_PROFILER", profile_row(".../folder/a.png"),
                 ">> textureCount : 1"]
        row = dt.parse(lines)["-"].finish()[0]
        self.assertTrue(row.partial)
        self.assertEqual(row.source, "unknown")

    def test_profile_and_structured_are_not_added(self):
        lines = ["## DALI_TEXTURE_MEMORY_PROFILER", profile_row(), ">> textureCount : 1",
                 upload().split(": ", 1)[1]]
        p = dt.parse(lines)["-"]
        self.assertEqual(len(p.finish()), 1)
        self.assertEqual(p.peak, 30720)

    def test_legacy_request(self):
        line = "TextureManager::RequestLoad( url=https://host/a.png?token=SECRET size=0x0 observer=0x1 ) Using cached texture"
        row = dt.parse([line])["-"].finish()[0]
        self.assertEqual((row.source, row.name, row.cached), ("server", "a.png", 1))
        self.assertNotIn("SECRET", str(row))


class Assets(unittest.TestCase):
    def test_opaque_and_transparent(self):
        info = inspect(png(), True, 75)
        self.assertTrue(info["alpha_channel"])
        self.assertFalse(info["alpha"])
        self.assertTrue(info["trials"][0]["exact_rgb"])
        self.assertEqual(len(info["trials"]), 2)
        self.assertTrue(inspect(png(color=(20, 0, 70, 71)), False, None)["alpha"])

    def test_astc_and_corrupt(self):
        self.assertEqual(astc(957, 504, 8, 8), 120960)
        header = b"\x13\xab\xa1\x5c\x08\x08\x01" + b"".join(i.to_bytes(3, "little") for i in (957, 504, 1))
        self.assertEqual(inspect(header + bytes(120960), False, None)["block"], "8×8")
        for raw in (header, b"", b"not an image"):
            self.assertIn("note", inspect(raw, False, None))

    def test_animation_has_no_static_comparison(self):
        out = io.BytesIO()
        Image.new("RGB", (12, 12)).save(out, "GIF", save_all=True, append_images=[Image.new("RGB", (12, 12), "blue")])
        info = inspect(out.getvalue(), True, 85)
        self.assertTrue(info["animated"])
        self.assertFalse(info["trials"])

    def test_multiple_responses_different_bodies(self):
        catalog = Catalog(True, None)
        catalog.add("https://a/b", png(), "server")
        catalog.add("https://a/b", png(color=(0, 0, 0, 1)), "server")
        row = catalog.combine([], None, None)[0]
        self.assertTrue(row["ambiguous"])
        self.assertNotIn("trials", row)

    def test_source_key_and_mapping(self):
        self.assertEqual(dt.key("hello"), "a430d84680aabd0b")
        self.assertEqual(dt.source("enbuf://2"), "buffer")
        self.assertEqual(dt.source("dali://3"), "external")
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root/"a.png").write_bytes(png())
            (root/"b.jpg").write_bytes(png())
            (root/"c.png").symlink_to(root/"b.jpg")
            catalog = Catalog(False, None)
            catalog.directory(root, "/opt/demo")
            items = catalog.combine(dt.parse([upload()])["12"].finish(), 4, None)
            self.assertEqual(len(items), 2)
            self.assertEqual(items[0]["codec"], "PNG")
            self.assertEqual(items[1]["evidence"], "inventory")
            self.assertEqual(items[1]["duplicate"], items[0]["duplicate"])
            self.assertIn("불일치", " ".join(items[1]["advice"]))
            catalog.add("/opt/demo/a.png", None, "local", device_bytes=11)
            row = catalog.combine(dt.parse([upload()])["12"].finish(), 4, None)[0]
            self.assertNotIn("codec", row)
            self.assertEqual(row["file_bytes"], 11)


class CLI(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.tmp = Path(tmp.name)
        self.sdb = self.tmp/"sdb"
        self.sdb.write_text("#!/bin/sh\n" + """case "$1" in
        devices) printf 'List of devices attached\\na\\tdevice\\nb\\tdevice\\nc\\toffline\\n';;
        -s) test "$2" = b || exit 3
            case "$3" in
            dlog) printf '%s\\n' '""" + upload() + """' 'I/OTHER ( 111): irrelevant' ;;
            shell) printf '123 /opt/demo/a.png\\n10 /opt/demo/x.dat\\n__IMAGE_TRACKER_OK__\\n';;
            *) exit 2;;
            esac;;
        *) exit 1;;
        esac""")
        self.sdb.chmod(0o700)

    def invoke(self, *args, ok=True):
        r = subprocess.run([ROOT/"image-tracker", *args, "-o", self.tmp/"output"],
                           text=True, capture_output=True, timeout=12)
        self.assertEqual(r.returncode == 0, ok, r.stderr)
        if ok:
            return json.loads((self.tmp/"output/report.json").read_text())

    def test_sdb_selection_and_inventory(self):
        self.invoke("capture", "--sdb", self.sdb, ok=False)
        self.invoke("capture", "--sdb", self.sdb, "--serial", "c", ok=False)
        info = self.invoke("capture", "--sdb", self.sdb, "--serial", "b", "--pid", "12",
                           "--device-dir", "/opt/demo")
        self.assertEqual(len(info["rows"]), 1)
        self.assertEqual(info["rows"][0]["device_bytes"], 123)
        self.assertEqual(info["rows"][0]["peak"], 30720)

    def test_inventory_without_events(self):
        self.invoke("inventory", "--sdb", self.sdb, "--serial", "b", "--device-dir", "/tmp/a;id", ok=False)
        info = self.invoke("inventory", "--sdb", self.sdb, "--serial", "b", "--device-dir", "/opt/demo")
        self.assertEqual(info["rows"][0]["evidence"], "inventory")
        self.invoke("demo", ok=False)

    def test_no_device_or_no_event(self):
        with patch.object(dt, "devices", return_value=[]):
            with self.assertRaises(ValueError):
                dt.choose("sdb", None)
        self.invoke("capture", "--sdb", self.sdb, "--serial", "b", "--pid", "10", ok=False)
        self.assertFalse((self.tmp/"output").exists())

    def test_har_redaction_and_csv_html(self):
        har = self.tmp/"demo.har"
        url = "https://user:password@example.invalid/=1%3C%2Fscript%3E.png?token=SECRET"
        item = {"request": {"url": url, "headers": ["ignored"]},
                "response": {"status": 200, "_transferSize": 0, "_fromDiskCache": True,
                             "content": {"mimeType": "image/png", "encoding": "base64",
                                         "text": base64.b64encode(png()).decode()}}}
        har.write_text(json.dumps({"log": {"entries": [item, item]}}))
        info = self.invoke("analyze", "--har", har)
        row, = info["rows"]
        self.assertEqual((row["codec"], row["source"], row["har_cache"], row["transfer_bytes"]), ("PNG", "server", 2, 0))
        for file in (self.tmp/"output").iterdir():
            self.assertNotIn("SECRET", file.read_text())
            self.assertNotIn("password", file.read_text())
        self.assertNotIn("=1</script>", (self.tmp/"output/report.html").read_text())
        with (self.tmp/"output/images.csv").open(encoding="utf-8-sig") as f:
            self.assertTrue(next(csv.DictReader(f))["name"].startswith("'="))


if __name__ == "__main__":
    unittest.main()
