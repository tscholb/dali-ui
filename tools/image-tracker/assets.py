"""Inspect only explicitly supplied files. No automatic fetches or image exports."""
import base64
import hashlib
import io
import json
import math
import warnings
from collections import Counter
from pathlib import Path

from PIL import Image as Pillow, ImageChops, ImageStat, features

from dalitrace import Image, key, label, source
from scan import local_files, inventory

TYPES = {".jpg": "JPEG", ".jpeg": "JPEG", ".png": "PNG", ".gif": "GIF", ".webp": "WEBP",
         ".bmp": "BMP", ".avif": "AVIF", ".astc": "ASTC", ".ktx": "KTX", ".svg": "SVG",
         ".heic": "HEIC", ".ico": "ICO", ".tif": "TIFF", ".tiff": "TIFF", ".ktx2": "KTX2",
         ".pkm": "PKM", ".heif": "HEIF", ".tvg": "TVG", ".apng": "PNG", ".jxl": "JXL"}
MAX_FILE = 64 * 1024 * 1024
MAX_PIXELS = 16777216


def trial(image, quality):
    buf = io.BytesIO()
    image.save(buf, "WEBP", lossless=quality is None, quality=quality or 85, method=4, exact=True)
    with Pillow.open(io.BytesIO(buf.getvalue())) as decoded:
        rgb = image.convert("RGB")
        diff = ImageChops.difference(rgb, decoded.convert("RGB"))
        if image.mode == "RGBA" and image.getchannel("A").tobytes() != decoded.convert("RGBA").getchannel("A").tobytes():
            return None
        mse = sum(ImageStat.Stat(diff).sum2) / (3 * image.width * image.height)
        if quality is None and mse:
            return None
        return {"codec": "WebP lossless" if quality is None else f"WebP Q{quality}",
                "bytes": buf.tell(), "exact_rgb": not mse,
                "psnr_db": round(10 * math.log10(255 ** 2 / mse), 2) if mse else None}


def inspect(raw, compare, quality):
    info = {"file_bytes": len(raw), "digest": hashlib.sha256(raw).hexdigest(), "trials": []}
    if raw[:4] == b"\x13\xab\xa1\x5c" and len(raw) >= 16:
        x, y, z = raw[4:7]
        w, h, depth = [int.from_bytes(raw[i:i+3], "little") for i in (7, 10, 13)]
        if w and h and x and y and z == depth == 1 and len(raw) == 16 + astc(w, h, x, y):
            info.update(codec="ASTC", width=w, height=h, block=f"{x}×{y}")
        else:
            info["note"] = "ASTC 헤더·크기 확인 필요"
        return info
    try:
        with warnings.catch_warnings(), Pillow.open(io.BytesIO(raw)) as im:
            warnings.simplefilter("error", Pillow.DecompressionBombWarning)
            info.update(codec=im.format, width=im.width, height=im.height)
            if im.width * im.height > MAX_PIXELS:
                return dict(info, note="대형 이미지 · 헤더만 확인")
            if getattr(im, "is_animated", False):
                return dict(info, animated=True, note="애니메이션 · 정적 변환 제외")
            if im.mode not in ("RGB", "RGBA", "L", "LA", "P", "1") or (im.format == "PNG" and raw[24] > 8):
                return dict(info, note="색상 정밀도 검토 필요")
            im.load()
            alpha = "A" in im.getbands() or "transparency" in im.info
            rgb = im.convert("RGBA" if alpha else "RGB")
            info.update(alpha=alpha and rgb.getchannel("A").getextrema()[0] < 255,
                        alpha_channel=alpha)
            if im.info.get("icc_profile") or im.info.get("exif") or im.info.get("gamma"):
                return dict(info, note="색상·방향 메타데이터 검토 필요")
            if compare and im.format != "WEBP":
                for q in ([None, quality] if quality else [None]):
                    result = trial(rgb, q)
                    if result:
                        info["trials"].append(result)
    except (OSError, ValueError, IndexError, SyntaxError, Pillow.DecompressionBombError,
            Pillow.DecompressionBombWarning, OverflowError):
        info["note"] = "디코딩 또는 변환 불가 · 파일 형식 확인"
    return info


def astc(w, h, x, y):
    return ((w + x - 1) // x) * ((h + y - 1) // y) * 16


class Catalog:
    def __init__(self, compare, quality):
        self.records = {}
        self.scanned = 0
        self.paths = set()
        self.expected = set()
        self.reused_paths = set()
        self.skipped = Counter()
        self.compare, self.quality = compare or bool(quality), quality
        if self.compare and not features.check("webp"):
            raise ValueError("WebP 인코딩을 지원하는 Pillow가 필요합니다.")

    def add(self, url, raw, origin, **extra):
        token = key(url)
        record = self.records.setdefault(token, {"name": label(url), "source": origin})
        if "har_count" in extra:
            record["har_count"] = record.get("har_count", 0) + extra.pop("har_count")
            record["har_cache"] = record.get("har_cache", 0) + extra.pop("har_cache")
            transfer = extra.pop("transfer")
            if transfer is not None:
                record["transfer_bytes"] = record.get("transfer_bytes", 0) + transfer
                record["transfer_samples"] = 1 + record.get("transfer_samples", 0)
        record.update(extra)
        if raw is not None:
            if "digest" in record:
                if record["digest"] != hashlib.sha256(raw).hexdigest():
                    record["ambiguous"] = True
                return
            record.update(inspect(raw, self.compare, self.quality))

    def file(self, url, relative, size, fmt, file=None):
        token = key(url)
        self.scanned += 1
        if not fmt and Path(relative).suffix.lower() not in TYPES and token not in self.expected:
            return
        meta = {"relative": relative, "header": fmt}
        if file is None:
            meta["device_bytes"] = size
        else:
            meta["file_bytes"] = size
        raw = None
        if file is not None:
            if size > MAX_FILE:
                meta["note"] = "파일 크기 제한 초과"
            elif fmt == "SVG" or (fmt is None and str(file).lower().endswith((".svg", ".tvg"))):
                meta["note"] = "벡터 리소스 · 정적 변환 제외"
            else:
                try:
                    with file.open("rb") as f:
                        raw = f.read(MAX_FILE + 1)
                    if len(raw) != size:
                        raw = None
                        meta["note"] = "탐색 중 파일 크기 변경"
                except OSError:
                    self.skipped["unreadable"] += 1
        self.paths.add(token)
        self.add(url, raw, "local", **meta)

    def directory(self, folder, prefix=None):
        root = Path(folder).resolve(strict=True)
        if not root.is_dir():
            raise ValueError("이미지 폴더가 필요합니다.")
        for file, size, fmt in local_files(root, self.skipped):
            relative = file.relative_to(root).as_posix()
            url = str(file) if prefix is None else prefix.rstrip("/") + "/" + relative
            self.file(url, relative, size, fmt, file)

    def device(self, sdb, serial, folder):
        for path, size, fmt in inventory(sdb, serial, folder, self.skipped):
            self.file(path, Path(path).relative_to(folder).as_posix(), size, fmt)

    def har(self, path):
        with open(path, encoding="utf-8-sig") as stream:
            entries = json.load(stream)["log"]["entries"]
        for event in entries:
            url = event["request"]["url"]
            response = event["response"]
            content = response.get("content", {})
            mime = content.get("mimeType", "").partition(";")[0].lower()
            if source(url) != "server" or not (mime.startswith("image/") or event.get("_resourceType") == "image"):
                continue
            status = response.get("status", 0)
            if not (200 <= status < 300 or status == 304):
                self.skipped["http_error"] += 1
                continue
            cached = any(response.get(k) or event.get(k) for k in ("_fromCache", "_fromDiskCache", "_fromMemoryCache"))
            transfer = response.get("_transferSize", event.get("_transferSize"))
            raw = None
            if content.get("encoding") == "base64" and content.get("text") and status != 304:
                try:
                    if len(content["text"]) <= MAX_FILE * 4 // 3:
                        raw = base64.b64decode(content["text"], validate=True)
                    else:
                        self.skipped["large_body"] += 1
                except ValueError:
                    self.skipped["invalid_body"] += 1
            self.add(url, raw, "server", har_count=1, har_cache=int(bool(cached)),
                     transfer=transfer if isinstance(transfer, int) and transfer >= 0 else None,
                     mime=mime if mime.startswith("image/") and len(mime) <= 50 else "")

    def combine(self, rows, block, scale):
        # One row per PID and requested resource. A path may have multiple
        # owners. Never join on basename, extension, byte count or proximity.
        rows = list(rows)
        # Different processes can also write into the same cache directory.
        owners = {}
        for item in rows:
            for path in item.cache_keys:
                if owners.setdefault(path, item.key) != item.key:
                    self.reused_paths.add(path)
        for item in rows:
            if item.cache_keys & self.reused_paths:
                item.cache_conflict = True
                item.cache_keys = item.cache_keys - self.reused_paths
        seen = {r.key for r in rows}
        for token, data in self.records.items():
            if token not in seen and (data.get("har_count") or token not in self.paths):
                rows.append(Image(token, data["name"], data["source"], evidence="har"))
        matched = set()
        for item in rows:
            if not item.partial:
                matched.update(({item.key} | item.cache_keys) & self.paths)
        for token in sorted(self.paths - matched):
            rows.append(Image(token, self.records[token]["name"], "local"))
        duplicates = Counter(r["digest"] for r in self.records.values() if "digest" in r)
        result = []
        for item in rows:
            files = [] if item.partial else sorted(({item.key} | item.cache_keys) & self.paths)
            status = ("untracked" if item.evidence == "inventory" else
                      "matched" if files else "log_only")
            data = self.records.get(item.key, {}).copy()
            if item.partial:
                data = {}
            if len(files) == 1 and files[0] != item.key:
                cache = self.records[files[0]]
                if data.get("digest") and cache.get("digest") and data["digest"] != cache["digest"]:
                    data["ambiguous"] = True
                else:
                    data.update(cache)
            digest = data.pop("digest", None)
            data.pop("name", None)
            data.pop("source", None)
            if digest and duplicates[digest] > 1:
                data["duplicate"] = digest[:12]
            if "device_bytes" in data:
                if data.get("file_bytes", data["device_bytes"]) != data["device_bytes"]:
                    data = {"device_bytes": data["device_bytes"], "note": "기기 파일과 PC 원본 크기 불일치 · 변환 비교 제외"}
                data["file_bytes"] = data["device_bytes"]
            if data.get("ambiguous"):
                data = {"note": "같은 주소에서 서로 다른 본문 확인 · 비교 제외", "ambiguous": True}
            data["status"] = status
            data["files"] = [self.records[k].get("relative", self.records[k]["name"]) for k in files]
            data["match_by"] = ("path" if item.key in files else "provider") if status == "matched" else None
            result.append(assess(item, data, block, scale))
        return result


def assess(item, data, block, scale):
    row = {**vars(item), **data, "decoded": sorted(item.decoded), "cache_keys": sorted(item.cache_keys),
           "variants": sorted(item.variants), "requested_sizes": sorted(item.requested_sizes)}
    notes = []
    ext = TYPES.get(Path(item.name).suffix.lower())
    row["format_hint"] = ext
    if item.partial:
        notes.append("경로가 잘려 동일한 뒷부분이 합쳐질 수 있음")
    if data.get("note"):
        notes.append(data["note"])
    codecs = sorted({r[0] for r in item.decoded if r[0] not in ("PLUGIN", "UNKNOWN")})
    row["decoders"] = codecs
    observed = data.get("codec") or data.get("header")
    if item.cache_conflict:
        notes.append("같은 캐시 경로가 다른 URL에 사용됨 · 연결 보류")
    if item.open_errors or item.decode_errors or item.download_errors:
        notes.append("열기·다운로드·디코딩 실패 기록 있음")
    if len(codecs) > 1 or (observed and codecs and observed not in codecs):
        notes.append("디코더와 현재 파일 형식 차이 · 교체 여부 확인")
    if ext and (observed or codecs) and ext != (observed or codecs[0]):
        notes.append("확장자와 실제 형식 불일치")
    if data.get("duplicate"):
        notes.append("동일 바이트 파일 존재 · 공유 가능성 확인")
    if data.get("alpha_channel") and not data.get("alpha"):
        notes.append("완전 불투명 · 알파 제거 후보")
    if item.simultaneous > 1 and item.evidence == "trace":
        notes.append("같은 리소스의 캐시 항목 동시 존재 · 요청 크기와 옵션 확인")
    if len(item.requested_sizes) > 1:
        notes.append("여러 크기로 요청됨")
    if item.rejected:
        notes.append(f"업로드 거부 {item.rejected}건 · 부분 업로드 용량 미집계")
    elif item.evidence == "trace" and not item.uploads:
        notes.append("업로드 미관측 · 캐시 재사용·취소 등 확인")
    # Keep comparisons per encoding or per single largest upload. They are alternatives.
    for t in data.get("trials", []):
        t["saved"] = data["file_bytes"] - t["bytes"]
        if t["saved"] > 0:
            field = "lossless_save" if t["codec"] == "WebP lossless" else "lossy_save"
            row[field] = max(t["saved"], row.get(field, 0))
            notes.append(t["codec"] + (" · 픽셀 일치" if t["exact_rgb"] else " · 화질 확인 필요"))
    if item.variants and item.evidence == "trace":
        w, h, fmt, planes, size = max(sorted(item.variants), key=lambda v: v[-1])
        plain = planes == 1 and fmt in ("RGB888", "RGBA8888", "RGB8888", "BGRA8888", "BGR8888")
        if block and plain and item.source == "local" and not data.get("animated") and not data.get("ambiguous"):
            cost = astc(w, h, block, block)
            if size > cost:
                row.update(astc_bytes=cost, astc_save=size-cost, block=block)
                notes.append(f"ASTC {block}×{block} 가정 · 기기 지원 및 화질 확인")
        if scale and plain and min(item.layout) > 0:
            ratio = max(item.layout[0] * scale / w, item.layout[1] * scale / h)
            if ratio < 1:
                width, height = math.ceil(w * ratio), math.ceil(h * ratio)
                saved = size - width * height * (size // (w*h))
                if saved > 0:
                    row.update(resize_save=saved, target=(width, height))
                    notes.append("레이아웃 대비 큰 업로드 · 확대 및 크롭 확인")
    row["advice"] = notes
    return row
