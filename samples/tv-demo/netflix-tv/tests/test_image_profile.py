# SPDX-License-Identifier: Apache-2.0
"""Local HAR tests. Never access a website or print a request URL."""
import base64
from pathlib import Path
import json
import runpy
import unittest

ROOT = Path(__file__).resolve().parents[1]
tool = runpy.run_path(str(ROOT / "tools/image-profile.py"))


class ImageProfileTest(unittest.TestCase):
    def setUp(self):
        self.groups = {role: {} for role in tool["ROLES"]}

    def test_requests_repeats_cache_and_missing_bodies(self):
        data = (ROOT.parent / "tv-home/res/media/live0.jpg").read_bytes()
        url = "https://img.nflxso.net/a?v=do-not-log"
        def entry(status=200, address=url, mime="image/webp", **response):
            return {"request": {"url": address}, "response": {
                "status": status, "content": {"mimeType": mime}, **response}}
        result = tool["analyze"]([
            entry(_transferSize=len(data) + 65, content={"mimeType": "image/jpeg", "encoding": "base64",
                                                        "text": base64.b64encode(data).decode()}),
            entry(_fromDiskCache=True, _transferSize=0),
            entry(304), entry(404, address="https://www.netflix.com/missing"),
            entry(address="https://notnetflix.com/icon"),
            entry(mime="video/mp4"),
        ], self.groups)
        self.assertEqual((result["requests"], result["unique_urls"]), (4, 2))
        self.assertEqual((result["success"], result["revalidated"], result["other_status"]), (2, 1, 1))
        self.assertEqual((result["transfer_known"], result["explicit_cache_hits"]), (2, 1))
        self.assertEqual(result["formats"], {"JPEG": 1, "WEBP": 1})
        self.assertEqual(result["dimensions"], {"384x216": 1})
        self.assertEqual(result["known_content_bytes"], len(data))
        self.assertEqual(result["known_transfer_bytes"], len(data) + 65)
        self.assertNotIn("do-not-log", json.dumps(result))
        self.assertFalse(any(self.groups.values()))

    def test_missing_and_invalid_bodies(self):
        for text in ("", "invalid", "YWJj"):
            self.assertIsNone(tool["body_sample"]({"encoding": "base64", "text": text}))
        self.assertEqual(tool["analyze"]([], self.groups)["requests"], 0)

    def test_role_compatibility(self):
        role = tool["compatible_role"]
        self.assertEqual(role((300, 420, 30000, "WEBP", False)), "poster")
        self.assertEqual(role((1279, 585, 132000, "WEBP", False)), "wide")
        self.assertEqual(role((957, 504, 70000, "WEBP", False)), "wide")
        self.assertEqual(role((344, 75, 7000, "WEBP", True)), "logo")
        self.assertIsNone(role((384, 216, 40000, "WEBP", False)))
        self.assertIsNone(role((1279, 585, 130000, "AVIF", False)))
        self.assertIsNone(role((40, 40, 1000, "PNG", True)))


if __name__ == "__main__":
    unittest.main()
