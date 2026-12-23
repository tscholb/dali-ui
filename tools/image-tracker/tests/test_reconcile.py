import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import dalitrace as dt
from assets import Catalog
from scan import device_script, sniff


def event(op, path, fields="", pid=77):
    return (f"I/DALI ( {pid}): [ImageTracker] v=1 event={op} key={dt.key(path)} "
            f"name={dt.label(path)} {fields}")


def decode(path, pid=77):
    return event("decode", path, "source=local codec=PNG original=48x24 size=24x12 planes=1 ok=1 us=33", pid)


class Reconcile(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.files = self.root / "app cache"
        self.files.mkdir()
        self.payload = self.files / "cache 01"
        Image.new("RGB", (48, 24), "blue").save(self.payload, "PNG")
        self.remote = "https://example.invalid/x.png?token=HIDDEN"
        self.local = "/app/data/cache 01"

    def run_cli(self, *args):
        out = self.root / "report"
        result = subprocess.run([ROOT/"image-tracker", *args, "--out", out],
                                text=True, capture_output=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr)
        files = list(out.iterdir())
        for path in files:
            self.assertNotIn("HIDDEN", path.read_text())
            self.assertNotIn(str(self.files), path.read_text())
        return json.loads((out / "report.json").read_text())

    def test_files_match_full_path_not_basename(self):
        sub = self.files / "nested"
        sub.mkdir()
        (sub / "cache 01").write_bytes(self.payload.read_bytes())
        (sub / "other.txt").write_text("not an image")
        (sub / "loop").symlink_to(self.files)
        (sub / "bad.jpg").write_bytes(self.payload.read_bytes())
        (sub / "hidden.png").symlink_to(self.payload)
        log = self.root / "log"
        log.write_text("\n".join([decode(self.local), event("open_failed", "/lost/cache 01")]))
        result = self.run_cli("analyze", "--log", log, "--map", f"/app/data={self.files}")
        self.assertEqual(result["scanned"], 4)
        self.assertEqual(result["file_count"], 3)
        rows = {r["key"]:r for r in result["rows"]}
        correct = rows[dt.key(self.local)]
        self.assertEqual((correct["status"], correct["match_by"], correct["decoders"]), ("matched","path",["PNG"]))
        self.assertEqual(correct["decoded"], [["PNG",48,24,24,12,1]])
        self.assertEqual(rows[dt.key("/app/data/nested/cache 01")]["status"], "untracked")
        self.assertEqual(rows[dt.key("/lost/cache 01")]["status"], "log_only")
        self.assertEqual(rows[dt.key("/lost/cache 01")]["open_errors"], 1)
        self.assertIn("불일치", str(rows[dt.key("/app/data/nested/bad.jpg")]["advice"]))

    def test_cache_provider_and_failed_attempts(self):
        ui = self.root / "ui"
        ui.write_text(event("request", self.remote, "source=server id=4 size=24x12 cached=0 forced=0"))
        worker = self.root / "worker"
        worker.write_text("\n".join([
            event("begin", self.remote, "request=99"),
            event("complete", self.local, "request=99 ok=1"),
            decode(self.local),
            event("download","https://example.invalid/failed", "bytes=0 us=9 ok=0"),
            event("decode", "/bad.png", "source=local codec=UNKNOWN original=0x0 size=0x0 planes=0 ok=0 us=2")]))
        data = self.run_cli("analyze", "--log", ui, "--log", worker, "--map", f"/app/data={self.files}")
        self.assertEqual(data["processes"][0]["errors"], 0)
        self.assertEqual(len(data["rows"]), 3)
        matched = data["rows"][0]
        self.assertEqual((matched["status"], matched["match_by"], matched["source"]), ("matched", "provider", "server"))
        self.assertEqual((matched["downloads"], matched["download_ok"], matched["decodes"], matched["requests"]), (1,1,1,1))
        self.assertEqual(matched["files"], ["cache 01"])
        self.assertEqual(data["rows"][1]["download_errors"], 1)
        self.assertEqual(data["rows"][2]["decode_errors"], 1)

    def test_same_slot_different_process_and_reused_path(self):
        lines = [event("begin",self.remote,"request=3"), event("complete", self.local,"request=3 ok=1"),
                 decode(self.local, 79), decode(self.local),
                 event("begin", "https://example.invalid/y.jpg","request=4"),
                 event("complete",self.local,"request=4 ok=1"), decode(self.local)]
        procs = dt.parse(lines)
        self.assertEqual(procs["79"].finish()[0].source, "local")
        rows = procs["77"].finish()
        self.assertTrue(all(r.cache_conflict and not r.cache_keys and r.decodes == 1 for r in rows))
        catalog = Catalog(False, None)
        catalog.directory(self.files, "/app/data")
        self.assertCountEqual([r["status"] for r in catalog.combine(rows, None, None)],
                              ["log_only", "log_only", "untracked"])

    def test_reuse_between_pids_does_not_hide_a_second_unambiguous_path(self):
        other = "/app/data/other"
        (self.files / "other").write_bytes(self.payload.read_bytes())
        log = self.root / "log"
        log.write_text("\n".join([
            event("begin", self.remote, "request=1"),
            event("complete", self.local, "request=1 ok=1"),
            event("begin", "https://example.invalid/b", "request=1", 79),
            event("complete", self.local, "request=1 ok=1", 79),
            event("begin", self.remote, "request=2"),
            event("complete", other, "request=2 ok=1")]))
        data = self.run_cli("analyze", "--log", log, "--map", f"/app/data={self.files}")
        a, b, c = data["rows"]
        self.assertTrue(a["cache_conflict"] and b["cache_conflict"])
        self.assertEqual((a["status"], a["files"]), ("matched", ["other"]))
        self.assertEqual((b["status"], c["status"]), ("log_only", "untracked"))

    def test_request_only_is_observed(self):
        trace = event("request", self.local, "source=local id=42 size=0x0 cached=0 forced=0")
        catalog = Catalog(False, None)
        catalog.directory(self.files, "/app/data")
        row, = catalog.combine(dt.parse([trace])["77"].finish(), None, None)
        self.assertEqual(row["status"], "matched")
        self.assertEqual((row["decodes"], row["uploads"]), (0, 0))

    def test_header_detection(self):
        samples = [(b"\xff\xd8\xff", "JPEG"), (b"\x13\xab\xa1\x5c", "ASTC"),
                   (b"RIFF0000WEBP", "WEBP"), (b"\x00\x00\x00\x18ftypavif", "AVIF"),
                   (b'<?xml version="1.0"?><svg xmlns="urn:x"/>',"SVG"), (b"html", None),
                   (bytes.fromhex("00000100000000000000"), None)]
        for header, expected in samples:
            self.assertEqual(sniff(header),expected)

    def test_device_shell_scans_nested_without_transferring_content(self):
        sub = self.files / "deep"
        sub.mkdir()
        (sub / "other").write_bytes(b"NOT-A-PICTURE")
        (sub / "a'$(echo hidden).dat").write_bytes(b"\xff\xd8\xffdata")
        (sub / "symlink").symlink_to(self.payload)
        shell = device_script(str(self.files))
        result = subprocess.run(["sh", "-c", shell], capture_output=True, text=True, check=True)
        self.assertIn("\tJPEG\t",result.stdout)
        self.assertIn("\tPNG\t",result.stdout)
        self.assertNotIn("NOT-A-PICTURE",result.stdout)
        self.assertNotIn("symlink",result.stdout)
        sdb = self.root/"mock-sdb"
        sdb.write_text('#!/bin/sh\nif [ "$1" = devices ]; then echo "test device"; '
                       'elif [ "$3" = shell ]; then sh -c "$4"; else exit 1; fi\n')
        sdb.chmod(0o700)
        log = self.root / "log"
        log.write_text(decode(str(self.payload)))
        result = self.run_cli("analyze","--log",log,"--sdb",sdb,"--device-dir",self.files)
        self.assertEqual((result["scanned"],result["file_count"]), (3,2))
        self.assertEqual([r["status"] for r in result["rows"]], ["matched","untracked"])
        self.assertEqual(result["rows"][0]["header"],"PNG")

    def test_capture_and_scan_with_provider_cache_and_no_extension(self):
        (self.files / "old").write_bytes(self.payload.read_bytes())
        sdb = self.root / "mock-sdb"
        sdb.write_text('#!/bin/sh\ncase "$1:$3" in\n'
                       'devices:) echo "test device" ;;\n'
                       '-s:dlog) cat <<\'LOG\'\n' + "\n".join([
                           event("begin", self.remote, "request=78"),
                           event("complete", str(self.payload), "request=78 ok=1"),
                           decode(str(self.payload)),
                           event("open_failed", "/app/missing.png")]) +
                       '\nLOG\n;;\n-s:shell) sh -c "$4" ;;\nesac\n')
        sdb.chmod(0o700)
        data = self.run_cli("capture", "--sdb", sdb, "--device-dir", self.files, "--seconds", "2")
        self.assertEqual([row["status"] for row in data["rows"]], ["matched", "log_only", "untracked"])
        self.assertEqual(data["rows"][0]["match_by"], "provider")
        self.assertEqual(data["rows"][0]["header"], "PNG")
        self.assertEqual(data["rows"][2]["files"], ["old"])

    def test_no_log_does_not_imply_unused(self):
        log = self.root/"log"
        log.write_text("no relevant events")
        data = self.run_cli("analyze", "--log", log, "--cache-dir", self.files)
        self.assertEqual(data["skipped"]["no_image_log"], 1)
        self.assertEqual(data["rows"][0]["status"], "untracked")


if __name__ == "__main__":
    unittest.main()
