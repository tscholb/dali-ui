#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Measure local Netflix art and per-action Chrome HAR files, optionally build 192 workloads."""
import argparse
import base64
from collections import Counter
import hashlib
import io
import json
import os
from pathlib import Path
import shlex
import statistics
import subprocess
import sys
import tempfile
from urllib.parse import urlsplit

from PIL import Image

HERE = Path(__file__).resolve().parent
RES = HERE.parents[1] / "tv-home/res"
ROLES = ("poster", "wide", "logo")
DOMAINS = ("netflix.com", "nflxso.net", "nflximg.net", "nflximg.com", "nflxext.com")
STAGES = ("home", "right", "down", "detail", "back", "warm")


def summarize(samples):
    sizes = [size for w, h, size in samples]
    return {
        "count": len(sizes),
        "dimensions": dict(Counter(f"{w}x{h}" for w, h, _ in samples)),
        "file_bytes": sum(sizes),
        "mean_bytes": round(statistics.mean(sizes)) if sizes else None,
        "median_bytes": statistics.median(sizes) if sizes else None,
        "rgba8_bytes_at_native_size": sum(w * h * 4 for w, h, _ in samples),
    }


def measure(path, expected=None):
    data = path.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if expected and digest != expected:
        raise ValueError(f"Original image failed SHA-256 verification: {path.name}")
    with Image.open(io.BytesIO(data)) as im:
        if im.format != {".webp": "WEBP", ".jpg": "JPEG"}[path.suffix]:
            raise ValueError(f"Unexpected encoding: {path.name}")
        if path.name.endswith("-logo.webp") and "A" not in im.getbands():
            raise ValueError(f"Missing logo alpha: {path.name}")
        im.load()
        return (im.width, im.height, len(data)), digest


def originals(media):
    rows = json.loads((HERE / "sources.json").read_text())
    return {role: [measure(media / f"{row['id']}-{role}.webp", row[role]["sha256"])[0]
                   for row in rows] for role in ROLES}


def body_sample(content):
    # HAR bodies can be absent, especially for cached resources. Never refetch a URL.
    text = content.get("text") or ""
    if content.get("encoding") != "base64" or not text or len(text) > 12 * 1024**2:
        return None
    try:
        raw = base64.b64decode(text, validate=True)
        with Image.open(io.BytesIO(raw)) as im:
            return im.width, im.height, len(raw), im.format, "A" in im.getbands()
    except (ValueError, OSError, Image.DecompressionBombError):
        return None


def compatible_role(sample):
    w, h, size, codec, alpha = sample
    if codec != "WEBP" or not (1000 <= size <= 2 * 1024**2):
        return None
    ratio = w / h
    if alpha and 200 <= w <= 800 and 40 <= h <= 300 and 1.4 <= ratio <= 8:
        return "logo"
    if not alpha and 160 <= w <= 900 and abs(ratio - 5 / 7) < .02:
        return "poster"
    if not alpha and 800 <= w <= 2560 and any(abs(ratio - r) < .06 for r in (957 / 504, 1279 / 585)):
        return "wide"
    return None


def analyze(entries, candidates):
    counts, formats, dims = Counter(), Counter(), Counter()
    unique = set()
    for entry in entries:
        response = entry.get("response", {})
        content = response.get("content", {})
        mime = (content.get("mimeType") or "").split(";")[0].strip().lower()
        url = entry.get("request", {}).get("url", "")
        host = (urlsplit(url).hostname or "").lower()
        if not any(host == d or host.endswith("." + d) for d in DOMAINS):
            continue
        if not mime.startswith("image/") and entry.get("_resourceType") != "image":
            continue
        counts["requests"] += 1
        unique.add(url)
        status = response.get("status", 0)
        if status == 304:
            counts["revalidated"] += 1
        elif not 200 <= status < 300:
            counts["other_status"] += 1
        if entry.get("_fromCache") or response.get("_fromDiskCache") or response.get("_fromMemoryCache"):
            counts["explicit_cache_hits"] += 1
        transfer = response.get("_transferSize", entry.get("_transferSize"))
        if isinstance(transfer, (int, float)) and transfer >= 0:
            counts["known_transfer_bytes"] += transfer
            counts["transfer_known"] += 1
            if transfer == 0:
                counts["zero_transfer"] += 1
        if not 200 <= status < 300:
            continue
        counts["success"] += 1
        sample = body_sample(content)
        size = content.get("size", -1)
        if sample:
            w, h, size, codec, alpha = sample
            dims[f"{w}x{h}"] += 1
            counts["dimensions_known"] += 1
            counts["rgba8_bytes_known_responses"] += w * h * 4
            role = compatible_role(sample)
            if role:
                candidates[role][url] = sample[:3]
            formats[codec] += 1
        else:
            formats[mime[6:].upper() if mime.startswith("image/") else "UNKNOWN"] += 1
        if isinstance(size, int) and size >= 0:
            counts["known_content_bytes"] += size
            counts["content_size_known"] += 1
    fields = ("requests", "success", "revalidated", "other_status", "explicit_cache_hits", "zero_transfer",
              "known_transfer_bytes", "transfer_known", "known_content_bytes", "content_size_known",
              "dimensions_known", "rgba8_bytes_known_responses")
    return {**{field: counts[field] for field in fields}, "unique_urls": len(unique),
            "formats": dict(formats), "dimensions": dict(dims)}


def make_art(dest, targets):
    dest = dest.expanduser().resolve()
    if dest.exists() or any((p / ".git").is_file() or (p / ".git/HEAD").is_file() for p in dest.parents):
        raise ValueError("Choose a new output directory outside Git.")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        exe = Path(tmp) / "make-art"
        out = Path(tmp) / "samples"
        out.mkdir()
        flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "cairo",
                                         "gdk-pixbuf-2.0", "libwebp"], text=True)
        subprocess.run(["c++", "-std=c++17", "-O2", "-pthread", f'-DRESOURCES_DIR="{RES}/"',
                        str(HERE / "sample-art.cpp"), "-o", str(exe), *shlex.split(flags)], check=True)
        rows = "".join(f"{i} {w} {h} {size}\n" for i, role in enumerate(ROLES)
                       for w, h, size in targets[role])
        subprocess.run([str(exe), str(out)], input=rows, text=True, check=True)
        result = {}
        seen = set()
        for role in ROLES:
            samples = []
            for i in range(192):
                target = targets[role][i % len(targets[role])]
                sample, digest = measure(out / f"{i + 12}-{role}.webp")
                if sample[:2] != target[:2] or digest in seen:
                    raise ValueError(f"Invalid or duplicated {role} at sample {i}")
                samples.append(sample)
                seen.add(digest)
            result[role] = summarize(samples)
        out.rename(dest)
        return result


def main():
    local = HERE.parents[4] / "tv-home-local/netflix"
    cache = Path(os.getenv("XDG_CACHE_HOME") or Path.home() / ".cache") / "dali/netflix-tv"
    default = os.getenv("NETFLIX_TV_MEDIA") or (local if (local / "titles.tsv").exists() else cache)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--media", type=Path, default=default)
    parser.add_argument("--har", action="append", default=[], metavar="STAGE=FILE",
                        help="local Chrome HAR per action: " + ", ".join(STAGES))
    parser.add_argument("--generate", type=Path, help="new art directory outside Git")
    args = parser.parse_args()
    result = {"har": {}}
    candidates = {role: {} for role in ROLES}
    for item in args.har:
        stage, _, path = item.partition("=")
        if stage not in STAGES or stage in result["har"] or not path:
            parser.error("Choose a unique stage and a file for each --har")
        data = json.loads(Path(path).expanduser().read_text(encoding="utf-8-sig"))
        result["har"][stage] = analyze(data["log"]["entries"], candidates)
    if not args.har or args.generate or (args.media / "titles.tsv").exists():
        baseline = originals(args.media)
        result["original_webp"] = {role: summarize(rows) for role, rows in baseline.items()}
        result["shared_jpeg"] = {role: summarize([measure(p)[0] for p in (RES / "media").glob(pattern)])
                                 for role, pattern in (("poster", "live*.jpg"), ("wide", "show*.jpg"))}
        if args.generate:
            targets = {role: list(candidates[role].values()) or baseline[role] for role in ROLES}
            result["source"] = {role: "har_geometry_match" if candidates[role] else "original_webp"
                                for role in ROLES}
            result["generated_webp"] = make_art(args.generate, targets)
    result["compatible_unique_webp"] = {role: len(items) for role, items in candidates.items()}
    print(json.dumps(result, indent=2, sort_keys=True))


if __name__ == "__main__":
    os.umask(0o077)
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        sys.exit(str(error))
