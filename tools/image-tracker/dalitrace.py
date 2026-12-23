"""Local, read-only SDB collection and DALi event reconstruction."""
import os
import re
import selectors
import subprocess
import sys
import time
from collections import Counter
from dataclasses import dataclass, field
from urllib.parse import unquote


def devices(sdb):
    result = subprocess.run([sdb, "devices"], capture_output=True, text=True, timeout=12, check=True)
    return [p[0] for line in result.stdout.splitlines()
            if len(p := line.split()) >= 2 and p[1] == "device" and not p[0].startswith("-")]


def choose(sdb, serial):
    found = devices(sdb)
    if not found:
        raise ValueError("연결된 SDB 기기가 없습니다. devices로 연결 상태를 확인하세요.")
    if serial is None and len(found) != 1:
        raise ValueError("기기가 여러 대입니다. --serial로 한 대를 선택하세요.")
    serial = serial or found[0]
    if serial not in found:
        raise ValueError("선택한 기기가 연결되어 있지 않습니다.")
    return serial


def capture(sdb, serial, seconds):
    # Do not clear the log buffer, change device settings, or save raw dlog.
    print(f"{seconds:g}초간 dlog 수집 중 · Ctrl+C로 수집 종료", file=sys.stderr)
    with subprocess.Popen([sdb, "-s", serial, "dlog", "-v", "brief"], stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL) as proc, selectors.DefaultSelector() as selector:
        try:
            selector.register(proc.stdout, selectors.EVENT_READ)
            end = time.monotonic() + seconds
            pending = b""
            while (remaining := end - time.monotonic()) > 0 and selector.select(remaining):
                chunk = os.read(proc.stdout.fileno(), 65536)
                if not chunk:
                    if proc.wait(timeout=2):
                        raise ValueError("SDB dlog 수집 실패. 기기 연결 및 로그 접근 권한을 확인하세요.")
                    if pending:
                        yield pending.decode("utf-8", "replace")
                    break
                lines = (pending + chunk).split(b"\n")
                pending = lines.pop()[:65536]
                for line in lines:
                    yield line.decode("utf-8", "replace")
        except KeyboardInterrupt:
            pass
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    proc.kill()


def key(url):
    """Same stable grouping key as internal/image-tracker.h, not a security boundary."""
    value = 14695981039346656037
    for b in url.encode():
        value = ((value ^ b) * 1099511628211) & 0xffffffffffffffff
    return f"{value:016x}"


def source(url):
    s = url.lower()
    if s.startswith(("http://", "https://", "ftp://", "ssh://")):
        return "server"
    if s.startswith(("enbuf://", "data:", "blob:")):
        return "buffer"
    if s.startswith("dali://"):
        return "external"
    if s.startswith(("/", "file://", "./", "../")):
        return "local"
    return "unknown"


def label(path):
    if path.lower().startswith(("data:", "blob:")):
        return "-"
    clean = re.split(r"[?#]", path, maxsplit=1)[0]
    if "://" in clean and "/" not in clean.split("://", 1)[1]:
        return "-"
    return "".join(c for c in unquote(clean.rsplit("/", 1)[-1]) if c.isprintable())[:140] or "-"


@dataclass
class Image:
    key: str
    name: str
    source: str
    pid: str = "-"
    evidence: str = "inventory"
    requests: int = 0
    cached: int = 0
    forced: int = 0
    uploads: int = 0
    rejected: int = 0
    evictions: int = 0
    requested_sizes: set = field(default_factory=set)
    variants: set = field(default_factory=set)
    layout: tuple = (0, 0)
    peak: int = 0
    current: int = 0
    largest: int = 0
    simultaneous: int = 0
    partial: bool = False
    open_errors: int = 0
    decodes: int = 0
    decode_errors: int = 0
    decode_us: int = 0
    decoded: set = field(default_factory=set)
    downloads: int = 0
    download_ok: int = 0
    download_errors: int = 0
    download_us: int = 0
    body_bytes: int = 0
    cache_keys: set = field(default_factory=set)
    cache_conflict: bool = False

    def variant(self, w, h, fmt, planes, size):
        self.variants.add((w, h, fmt, planes, size))
        self.largest = max(self.largest, size)


# -v brief. Avoid parsing a C++ function's line number as a PID.
PID = re.compile(r"(?:^|\s)[VDIWEF]/[^()\n]*\(\s*(\d+)(?:\s*[:,]\s*\d+)?\s*\)\s*:")
ROW = re.compile(r"\|\s*\d+\s*\|\s*(\d+)\s*\|\s*(.*?)\s*\|\s*(\d+) x\s*(\d+)\s*\|\s*(\d+)\s*\|\s*([\d.]+)\s*\|")
DEBUG = re.compile(r"TextureManager::RequestLoad\( url=(.*?) size=(\d+)x(\d+) observer=.*?\) (Using cached|New texture)")
FORMATS = "INVALID A8 L8 LA88 RGB565 BGR565 RGBA4444 BGRA4444 RGBA5551 BGRA5551 RGB888 RGB8888 BGR8888 RGBA8888 BGRA8888".split()
BLOCKS = "4×4 5×4 5×5 6×5 6×6 8×5 8×6 8×8 10×5 10×6 10×8 10×10 12×10 12×12".split()


def pixel_name(fmt, planes):
    if planes > 1:
        return f"{planes} planes"
    if 0 <= fmt < len(FORMATS):
        return FORMATS[fmt]
    if 27 <= fmt <= 54:
        return "ASTC " + BLOCKS[(fmt - 27) % 14]
    return f"DALi #{fmt}"


def dims(raw):
    if not re.fullmatch(r"\d{1,8}x\d{1,8}", raw):
        raise ValueError("invalid dimensions")
    return tuple(map(int, raw.split("x")))


class Process:
    def __init__(self, pid):
        self.pid = pid
        self.tracked = {}
        self.adaptor = {}
        self.pending = {}
        self.aliases = {}
        self.reused_paths = set()
        self.layouts = {}
        self.active = {}
        self.known = {}
        self.counts = Counter()
        self.profile = {}
        self.frame = None
        self.debug = {}
        self.snapshots = 0
        self.live = self.peak = 0
        self.errors = 0
        self.unmatched = 0
        self.events = 0

    def remove(self, slot):
        old, size = self.active.pop(slot)
        self.counts[old.key] -= 1
        old.current -= size
        self.live -= size

    def adaptor_event(self, token, op, data):
        # Download provider IDs and temporary path mappings belong to one PID.
        # Only an explicit successful completion can connect a path to a URL.
        def number(field):
            val = int(data[field])
            if not 0 <= val < 2**63:
                raise ValueError("bad counter")
            return val

        if op in ("begin", "complete"):
            request = number("request")
        if op == "complete":
            ok = number("ok")
            remote = self.pending.pop(request, None)
            if remote is None:
                self.unmatched += 1
                return
            if not ok or token == "0" * 16:
                remote.download_errors += 1
                return
            remote.download_ok += 1
            previous = self.aliases.get(token)
            if previous and previous != remote.key:
                self.adaptor[previous].cache_conflict = True
                self.adaptor[previous].cache_keys.discard(token)
                self.reused_paths.add(token)
            if token in self.reused_paths:
                remote.cache_conflict = True
            else:
                remote.cache_keys.add(token)
            self.aliases[token] = remote.key
            return

        origin = "server" if op in ("begin", "download") else "local"
        if op == "decode":
            origin = data["source"]
            if origin not in ("local", "server", "buffer"):
                raise ValueError("bad source")
            original, size = dims(data["original"]), dims(data["size"])
            codec = data["codec"]
            if not re.fullmatch("[A-Z0-9_]{1,20}", codec):
                raise ValueError("bad decoder")
            planes, ok, duration = number("planes"), number("ok"), number("us")
        if op == "download":
            ok, duration, length = number("ok"), number("us"), number("bytes")

        if origin == "local" and token in self.aliases:
            item = self.adaptor[self.aliases[token]]
        else:
            item = self.adaptor.setdefault(token, Image(token, label(data["name"]), origin, self.pid, "adaptor"))
        if op == "open_failed":
            item.open_errors += 1
        elif op == "decode":
            item.decodes += 1
            item.decode_us += duration
            item.decode_errors += int(not ok)
            if ok:
                item.decoded.add((codec, *original, *size, planes))
        else:
            item.downloads += 1
            if op == "begin":
                self.pending[request] = item
            else:
                item.download_us += duration
                item.body_bytes += length
                item.download_ok += int(bool(ok))
                item.download_errors += int(not ok)

    def event(self, data):
        token, op = data["key"], data["event"]
        if data["v"] != "1" or not re.fullmatch("[0-9a-f]{16}", token):
            raise ValueError("invalid event")
        if op in ("open_failed", "decode", "download", "begin", "complete"):
            self.adaptor_event(token, op, data)
            return
        if op == "layout":
            size = dims(data["size"])
            self.layouts[token] = tuple(map(max, self.layouts.get(token, (0, 0)), size))
            return
        slot = int(data["id"])
        if op == "evict":
            known = self.known.get(slot) == token
            if known:
                self.known.pop(slot)
                self.tracked[token].evictions += 1
            if slot in self.active and self.active[slot][0].key == token:
                self.remove(slot)
            elif not known:
                self.unmatched += 1
            return
        w, h = dims(data["size"])
        if data["source"] not in ("server", "local", "buffer", "external", "unknown"):
            raise ValueError("invalid source")
        if op == "request":
            cached, forced = int(data["cached"]), int(data["forced"])
            if cached not in (0, 1) or forced not in (0, 1):
                raise ValueError("invalid flags")
        elif op in ("upload", "rejected"):
            planes, size = int(data["planes"]), int(data["bytes"])
            fmt = pixel_name(int(data["format"]), planes)
            if op == "upload" and (min(w, h, planes, size) <= 0 or size > 2**48):
                raise ValueError("invalid payload")
        else:
            raise ValueError("unknown event")
        item = self.tracked.setdefault(token, Image(token, label(data["name"]), data["source"], self.pid, "trace"))
        self.known[slot] = token
        if slot in self.active and self.active[slot][0].key != token:
            self.unmatched += 1
            self.remove(slot)
        if op == "request":
            item.requests += 1
            item.cached += int(cached and not forced)
            item.forced += forced
            item.requested_sizes.add((w, h))
        else:
            if slot in self.active:
                self.remove(slot)
            if op == "rejected":
                item.rejected += 1
                return
            item.uploads += 1
            item.variant(w, h, fmt, planes, size)
            self.active[slot] = (item, size)
            self.counts[token] += 1
            item.simultaneous = max(item.simultaneous, self.counts[token])
            item.current += size
            item.peak = max(item.current, item.peak)
            self.live += size
            self.peak = max(self.peak, self.live)

    def feed(self, line):
        try:
            if "[ImageTracker]" in line:
                self.errors += line.count("[ImageTracker]") - 1
                fields = line.rsplit("[ImageTracker]", 1)[1].split()
                self.event(dict(part.split("=", 1) for part in fields if "=" in part))
                self.events += 1
            elif "## DALI_TEXTURE_MEMORY_PROFILER" in line and "will print" not in line:
                if self.frame is not None:
                    self.errors += 1
                self.frame = []
            elif self.frame is not None and ">> textureCount" in line:
                count = int(line.split(">> textureCount", 1)[1].split(":")[1].split()[0])
                if len(self.frame) == count:
                    self.snapshot()
                else:
                    self.errors += 1
                self.frame = None
            elif self.frame is not None and (m := ROW.search(line)):
                self.frame.append(m.groups())
            elif (m := DEBUG.search(line)):
                url, w, h, kind = m.groups()
                token = key(url)
                item = self.debug.setdefault(token, Image(token, label(url), source(url), self.pid, "request"))
                item.requests += 1
                item.requested_sizes.add((int(w), int(h)))
                item.cached += kind == "Using cached"
        except (ValueError, KeyError, IndexError, OverflowError):
            self.errors += 1

    def snapshot(self):
        self.snapshots += 1
        counts = Counter()
        for item in self.profile.values():
            item.current = 0
        for hint, path, w, h, bpp, mb in self.frame:
            if not 1000 <= int(hint) < 2000:
                continue
            url = re.sub(r"\([YUVA]\)$", "", path)
            token = key(url)
            item = self.profile.setdefault(token, Image(token, label(url), source(url), self.pid, "profile"))
            item.partial = url.startswith("...")
            w, h, bpp = int(w), int(h), int(bpp)
            size = w * h * bpp if bpp else round(float(mb) * 1048576)
            item.variant(w, h, f"{bpp} B/px" if bpp else "profile", 1, size)
            item.current += size
            item.peak = max(item.peak, item.current)
            counts[token] += 1
            item.simultaneous = max(item.simultaneous, counts[token])

    def finish(self):
        if self.frame is not None:
            self.errors += 1
        rows = dict(self.debug)
        for token, item in self.profile.items():
            if token in self.debug:
                item.requests = self.debug[token].requests
                item.cached = self.debug[token].cached
                item.requested_sizes = self.debug[token].requested_sizes
            rows[token] = item
        # A legacy profiler snapshot may have truncated a URL. Do not add a
        # second estimate for that process when structured events are present.
        if self.tracked:
            rows = {**self.debug, **self.tracked}
        for token, record in self.adaptor.items():
            if token in rows:
                item = rows[token]
                for attr in ("open_errors", "decodes", "decode_errors", "decode_us", "decoded",
                             "downloads", "download_ok", "download_errors", "download_us",
                             "body_bytes", "cache_keys", "cache_conflict"):
                    setattr(item, attr, getattr(record, attr))
            else:
                rows[token] = record
        for token, item in rows.items():
            item.layout = self.layouts.get(token, (0, 0))
        return list(rows.values())


def parse(lines, only_pid=None):
    procs = {}
    for line in lines:
        if not any(mark in line for mark in ("[ImageTracker]", "DALI_TEXTURE_MEMORY_PROFILER",
                                              ">> textureCount", "|", "TextureManager::RequestLoad(")):
            continue
        m = PID.search(line)
        pid = m[1] if m else "-"
        if only_pid is not None and pid != str(only_pid):
            continue
        if pid not in procs and " | " in line and "ImageTracker" not in line:
            continue
        procs.setdefault(pid, Process(pid)).feed(line)
    return procs
