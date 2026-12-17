#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prepare the 12-title media cache and 192 sets of generated artwork outside Git."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import html
import json
import os
from http.client import HTTPException
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
from urllib.error import HTTPError, URLError
from urllib.parse import urlsplit
from urllib.request import Request, urlopen

HERE = Path(__file__).resolve().parent
TOOLS = HERE / "tools"
SOURCES = json.loads((TOOLS / "sources.json").read_text(encoding="utf-8"))
FILES = {"poster": "-poster.webp", "wide": "-wide.webp", "logo": "-logo.webp",
         "trailer": "-trailer.mp4"}
TV_WIDE = (957, 504)
WIDE_QUALITY = 90


def default_dir():
    if os.getenv("NETFLIX_TV_MEDIA"):
        return Path(os.environ["NETFLIX_TV_MEDIA"])
    local = HERE.parents[3] / "tv-home-local/netflix"
    if (local / "titles.tsv").is_file():
        return local
    return Path(os.getenv("XDG_CACHE_HOME") or Path.home() / ".cache") / "dali/netflix-tv"


def outside_git(path):
    for parent in (path, *path.parents):
        git = parent / ".git"
        if git.is_file() or (git / "HEAD").is_file():
            raise ValueError(f"choose a private directory outside Git: {path}")


def digest(path):
    if not path.is_file() or path.is_symlink():
        return None
    h = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def imdb_mp4(page, video_id, filename):
    # Resolve a fresh signed URL for this exact video and rendition only.
    page = html.unescape(page.replace(r"\/", "/"))
    for escape, char in [(r"\u0026", "&"), (r"\u002F", "/"), (r"\u003D", "=")]:
        page = page.replace(escape, char).replace(escape.lower(), char)
    for url in re.findall(r"""https://[^"'<>\s\\]+""", page):
        link = urlsplit(url)
        if (link.hostname in ("imdb-video.media-imdb.com", "imdb-video.media-imdb.com.s3.amazonaws.com")
                and link.path == f"/{video_id}/{filename}"):
            return url
    raise ValueError(f"public IMDb page has no matching {filename}")


def request(url):
    return urlopen(Request(url, headers={"Accept-Language": "ko-KR,ko;q=0.9,en;q=0.8",
                                        "User-Agent": "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
                                                      "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36"}),
                   timeout=45)


def fetch_once(asset, target):
    url = asset["url"]
    if "filename" in asset:
        with request(url) as response:
            page = response.read(12 * 1024 * 1024).decode("utf-8")
        url = imdb_mp4(page, urlsplit(url).path.split("/")[2], asset["filename"])
    with request(url) as response, target.open("wb") as output:
        for block in iter(lambda: response.read(1024 * 1024), b""):
            if output.tell() + len(block) > 80 * 1024 * 1024:
                raise ValueError("unexpected download size")
            output.write(block)
    if digest(target) != asset["sha256"]:
        raise ValueError("SHA-256 mismatch, check the original source")


def fetch(asset, target):
    for attempt in range(3):
        try:
            return fetch_once(asset, target)
        except (URLError, HTTPException, TimeoutError, ConnectionError) as exc:
            if isinstance(exc, HTTPError) and exc.code not in (408, 429, 500, 502, 503, 504):
                raise
            if attempt == 2:
                raise
            time.sleep(2 ** attempt)


def preview(trailer, target):
    if shutil.which("ffmpeg"):
        cmd = ["ffmpeg", "-nostdin", "-v", "error", "-ss", "10", "-i", str(trailer),
               "-t", "7.5", "-map", "0:v:0", "-an", "-c:v", "copy", str(target)]
    else:
        helper = target.parent / "preview"
        if not helper.exists():
            flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "libavformat",
                                             "libavcodec", "libavutil"], text=True)
            subprocess.run(["cc", str(TOOLS / "preview.c"), "-o", str(helper), *shlex.split(flags)], check=True)
        cmd = [str(helper), str(trailer), str(target)]
    subprocess.run(cmd, check=True)
    data = target.read_bytes()
    if data[4:8] != b"ftyp" or b"moov" not in data or b"avc1" not in data or b"mp4a" in data:
        raise ValueError("expected a silent H.264 preview")


def catalog():
    lines = []
    for row in SOURCES:
        values = [row[key] for key in ("id", "name", "info", "story")]
        lines.append("\t".join(values + list(map(str, row["logo"]["size"]))))
    return ("\n".join(lines) + "\n").encode("utf-8")


def prepare(root, work, check):
    files = {}
    failures = []
    for row in SOURCES:
        code = row["id"]
        if not re.fullmatch("[0-9]{8}", code):
            raise ValueError("invalid title ID")
        try:
            for kind, suffix in FILES.items():
                path = root / (code + suffix)
                asset = row[kind]
                if digest(path) != asset["sha256"]:
                    if check:
                        raise ValueError("missing or SHA-256 mismatch")
                    print(f"Fetching {row['name']} / {kind}", flush=True)
                    fetch(asset, work / path.name)
                    (work / path.name).replace(path)
                files[path.name] = asset["sha256"]
            path = root / (code + ".mp4")
            stamp = root / (code + ".preview.sha256")
            actual = digest(path)
            if actual != row["preview_sha256"] and not (
                    actual and stamp.is_file() and stamp.read_text().strip() == actual):
                if check:
                    raise ValueError("missing or invalid preview")
                preview(root / (code + FILES["trailer"]), work / path.name)
                actual = digest(work / path.name)
                (work / path.name).replace(path)
                (work / stamp.name).write_text(actual + "\n")
                (work / stamp.name).replace(stamp)
            files[path.name] = actual
        except (OSError, ValueError, HTTPException, subprocess.SubprocessError) as exc:
            failures.append(f"{row['name']} ({path.name}): {exc}")
    if failures:
        raise ValueError("\n".join(failures))
    path = root / "titles.tsv"
    expected = catalog()
    files[path.name] = hashlib.sha256(expected).hexdigest()
    if digest(path) != files[path.name]:
        if check or path.exists():
            raise ValueError(f"{path} missing or different from the 12-title catalog. Use a fresh --output directory.")
        (work / path.name).write_bytes(expected)
        (work / path.name).replace(path)
    if len(files) != 61:
        raise ValueError("expected 12 distinct titles, 60 media files and titles.tsv")
    return files


def sample_files(root):
    # Only stage the fixed artwork names. Never copy HAR files or reports.
    directory = root / "samples"
    if directory.is_symlink():
        raise ValueError("Refusing to stage a symlinked samples directory")
    names = ["art.tsv"] + [f"{i}-{role}.webp" for i in range(12, 204)
                           for role in ("poster", "wide", "logo")]
    files = {}
    for name in names:
        path = directory / name
        checksum = digest(path)
        if not checksum:
            raise ValueError(f"Missing sample artwork: {name}")
        if name == "art.tsv":
            lines = path.read_text(encoding="utf-8").splitlines()
            if len(lines) != 192 or any(not line.startswith(f"{i}\t") for i, line in enumerate(lines, 12)):
                raise ValueError("Invalid sample index")
        else:
            with path.open("rb") as f:
                header = f.read(12)
            if (header[:4] != b"RIFF" or header[8:] != b"WEBP" or
                    int.from_bytes(header[4:8], "little") + 8 != path.stat().st_size):
                raise ValueError(f"Invalid WebP fixture: {name}")
        files["samples/" + name] = checksum
    if len(set(files.values())) != len(files):
        raise ValueError("Duplicate sample artwork")
    return files


def generate_art(root, dest):
    print("Generating 192 posters, wide stills and transparent logos...", flush=True)
    subprocess.run([sys.executable, str(TOOLS / "image-profile.py"), "--media", str(root),
                    "--generate", str(dest)], stdout=subprocess.DEVNULL, check=True,
                   env={**os.environ, "NETFLIX_TV_ASTC": "0"})


def prepare_art(root, work, check):
    # Reuse a complete set without requiring the host image generation tools.
    directory = root / "samples"
    stamp = root / ".sample-art.sha256"
    if directory.is_symlink() or stamp.is_symlink():
        raise ValueError("Refusing to follow a sample artwork symlink")
    expected = stamp.read_text() if stamp.exists() else None
    try:
        files = sample_files(root)
        if expected is not None and expected != json.dumps(files, sort_keys=True):
            raise ValueError("Sample artwork SHA-256 mismatch")
    except ValueError:
        if check:
            raise
        fresh = work / "samples"
        generate_art(root, fresh)
        files = sample_files(work)
        if not directory.exists():
            fresh.rename(directory)
        else:
            index = directory / "art.tsv"
            if index.exists() and digest(index) != files["samples/art.tsv"]:
                raise ValueError("Preserving a different sample index. Choose a fresh --output directory.")
            # Leave unrelated local files in place, and publish the index last.
            for name in sorted(files, key=lambda n: n.endswith(".tsv")):
                if digest(root / name) != files[name]:
                    (work / name).replace(root / name)
    if not check and expected != json.dumps(files, sort_keys=True):
        temp = work / stamp.name
        temp.write_text(json.dumps(files, sort_keys=True))
        temp.replace(stamp)
    return files


def encode_tv_wide(source, target):
    # Match the TV aspect ratio without stretching or changing the source cache.
    try:
        from PIL import Image, ImageOps
    except ImportError as error:
        raise ValueError("TV wide preparation requires python3-pil with WebP support") from error
    with Image.open(source) as image:
        if image.format != "WEBP":
            raise ValueError(f"Expected a WebP wide still: {source}")
        wide = ImageOps.fit(image, TV_WIDE, method=getattr(Image, "Resampling", Image).LANCZOS)
        wide.save(target, format="WEBP", quality=WIDE_QUALITY)
    with Image.open(target) as result:
        if result.format != "WEBP" or result.size != TV_WIDE:
            raise ValueError(f"Invalid TV wide output for {source}")
        result.load()


def prepare_tv_wide(root, work, originals, check):
    dest = root / "tv-wide"
    stamp = root / ".tv-wide.sha256"
    if any(path.is_symlink() for path in (dest, dest / "samples", stamp)):
        raise ValueError("Refusing to follow a TV wide cache symlink")
    previous = json.loads(stamp.read_text()) if stamp.is_file() else {}
    sources = [name for name in originals if name.endswith("-wide.webp")]
    if len(sources) != 204:
        raise ValueError("TV wide preparation needs the full 204-title catalog")

    def convert(name):
        relative = "tv-wide/" + name
        output = root / relative
        if output.is_symlink():
            raise ValueError(f"Invalid TV wide path: {relative}")
        recipe = [originals[name], *TV_WIDE, WIDE_QUALITY]
        cached = digest(output)
        if cached and previous.get(relative) == recipe + [cached]:
            return relative, recipe + [cached]
        if check:
            raise ValueError(f"Missing, stale or damaged {relative}. Run --offline to rebuild")
        temp = work / relative
        temp.parent.mkdir(parents=True, exist_ok=True)
        encode_tv_wide(root / name, temp)
        output.parent.mkdir(parents=True, exist_ok=True)
        temp.replace(output)
        return relative, recipe + [digest(output)]

    with ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 1)) as pool:
        records = dict(pool.map(convert, sorted(sources)))
    if not check and records != previous:
        temp = work / stamp.name
        temp.write_text(json.dumps(records, sort_keys=True))
        temp.replace(stamp)
    print(f"TV wide: {len(records)} WebP stills at {TV_WIDE[0]}x{TV_WIDE[1]}")
    return {name: entry[-1] for name, entry in records.items()}


def encode_astc(source, target, block):
    # Use a lossless intermediate. astcenc does not read WebP directly.
    encoder = os.getenv("ASTCENC", "astcenc")
    if not shutil.which(encoder):
        raise ValueError("Install astcenc or set ASTCENC to the Arm encoder executable")
    try:
        from PIL import Image
    except ImportError as error:
        raise ValueError("ASTC preparation requires python3-pil") from error
    png = target.with_suffix(".png")
    with Image.open(source) as image:
        width, height = image.size
        image.convert("RGBA").save(png, compress_level=1)
    subprocess.run([encoder, "-cl", str(png), str(target), f"{block}x{block}", "-medium",
                    "-j", "1", "-silent"], check=True)
    png.unlink()
    # Raw ASTC, a single 2D slice with no mipmaps.
    header = (b"\x13\xab\xa1\x5c" + bytes((block, block, 1)) +
              width.to_bytes(3, "little") + height.to_bytes(3, "little") + b"\x01\x00\x00")
    size = 16 + 16 * ((width + block - 1) // block) * ((height + block - 1) // block)
    with target.open("rb") as stream:
        if stream.read(16) != header or target.stat().st_size != size:
            raise ValueError(f"Invalid ASTC output for {source}")


def prepare_astc(root, work, originals, check, high_res=False):
    # Only convert the full, verified local catalog and the two UI images.
    # Keep the cache manifest on the host, never in the TV package.
    dest = root / "astc"
    stamp = root / ".astc.sha256"
    for path in (dest, dest / "samples", dest / "ui", dest / "tv-wide", dest / "tv-wide/samples", stamp):
        if path.is_symlink():
            raise ValueError(f"Refusing an ASTC cache symlink: {path}")
    previous = json.loads(stamp.read_text()) if stamp.is_file() else {}
    images = {name: (root / name, sha) for name, sha in originals.items()
              if name.endswith(".webp") and
              (high_res or name.startswith("tv-wide/") or not name.endswith("-wide.webp"))}
    for icon in ("ui/nav-search.png", "ui/nav-smile.png"):
        source = HERE.parent / "tv-home/res" / icon
        images[icon] = (source, digest(source))
    if len(images) != (818 if high_res else 614):
        raise ValueError("ASTC needs the full TV catalog and 2 UI icons")

    def convert(name):
        source, sha = images[name]
        if name.startswith("tv-wide/"):
            block = 8
        elif name.endswith(("-logo.webp", ".png")):
            block = 4
        else:
            block = 6
        relative = "astc/" + str(Path(name).with_suffix(".astc"))
        output = root / relative
        if not sha or output.is_symlink():
            raise ValueError(f"Missing input or invalid ASTC path for {name}")
        cached = digest(output)
        if cached and previous.get(relative) == [sha, block, cached]:
            return relative, [sha, block, cached]
        if check:
            raise ValueError(f"Missing, stale or damaged {relative}. Run --offline --astc to rebuild")
        temp = work / relative
        temp.parent.mkdir(parents=True, exist_ok=True)
        encode_astc(source, temp, block)
        output.parent.mkdir(parents=True, exist_ok=True)
        temp.replace(output)
        return relative, [sha, block, digest(output)]

    with ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 1)) as pool:
        records = dict(pool.map(convert, sorted(images)))
    # A TV-only run must not discard cached hashes for optional 6x6 wides.
    updated = {**previous, **records}
    if not check and updated != previous:
        temp = work / stamp.name
        temp.write_text(json.dumps(updated, sort_keys=True))
        temp.replace(stamp)
    sizes = {name: (root / name).stat().st_size - 16 for name in records}
    total = sum(size for name, size in sizes.items() if "tv-wide/" in name or not name.endswith("-wide.astc"))
    print(f"TV ASTC: 614 textures, {total / 1048576:.2f} MiB payload (sum across catalog)")
    if high_res:
        total = sum(size for name, size in sizes.items() if "tv-wide/" not in name)
        print(f"High-res ASTC: 614 textures, {total / 1048576:.2f} MiB payload (sum across catalog)")
    return {name: entry[2] for name, entry in records.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=default_dir(), help="private media directory outside Git")
    parser.add_argument("--check", action="store_true", help="verify offline without changing the cache")
    parser.add_argument("--offline", action="store_true", help="verify existing originals without downloading")
    parser.add_argument("--astc", action="store_true", help="include pre-encoded ASTC textures alongside originals")
    parser.add_argument("--high-res", action="store_true", help="with --astc, also prepare original-size 6x6 wides")
    parser.add_argument("--base-only", action="store_true", help="prepare or check just the 61 base files")
    parser.add_argument("--print-dir", action="store_true", help="print the selected cache directory and exit")
    parser.add_argument("--stage", type=Path, help="copy only verified files into a new private GBS input directory")
    args = parser.parse_args()
    if args.astc and args.base_only:
        parser.error("--astc requires the full catalog, omit --base-only")
    if args.high_res and not args.astc:
        parser.error("--high-res only needs preparation with --astc. Original WebPs are always kept.")
    root = args.output.expanduser().resolve()
    if args.print_dir:
        print(root)
        return
    if not args.check:
        outside_git(root)
        existing = root / "titles.tsv"
        if existing.exists() and existing.read_bytes() != catalog():
            raise ValueError(f"preserving custom {existing}. Use a fresh --output directory.")
        root.mkdir(mode=0o700, parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=None if args.check else root) as tmp:
        files = prepare(root, Path(tmp), args.check or args.offline)
        if not args.base_only:
            files.update(prepare_art(root, Path(tmp), args.check or args.offline))
            files.update(prepare_tv_wide(root, Path(tmp), files, args.check))
        if args.astc:
            files.update(prepare_astc(root, Path(tmp), files, args.check, args.high_res))
    if args.stage:
        outside_git(args.stage.resolve())
        args.stage.mkdir(mode=0o700)
        with (args.stage / "SHA256SUMS").open("w") as sums:
            for name, checksum in files.items():
                (args.stage / name).parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(root / name, args.stage / name)
                if digest(args.stage / name) != checksum:
                    raise ValueError(f"file changed during staging: {name}")
                print(f"{checksum}  {name}", file=sums)
    print(f"Verified {len(files)} files in {root}")


if __name__ == "__main__":
    os.umask(0o077)
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(str(error))
