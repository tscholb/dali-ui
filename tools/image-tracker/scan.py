"""Discover images below a PC or SDB root, without copying device files."""
import os
import re
import shlex
import subprocess
from pathlib import Path

# Shared by the PC header reader and the on-device POSIX shell classifier.
MAGIC = {
    "89504e470d0a1a0a*": "PNG", "ffd8ff*": "JPEG", "474946383761*": "GIF", "474946383961*": "GIF",
    "52494646????????57454250*": "WEBP", "424d????????00000000*": "BMP",
    "13aba15c*": "ASTC", "ab4b5458203131bb0d0a1a0a*": "KTX", "ab4b5458203230bb0d0a1a0a*": "KTX2",
    "00000100??00??????00*": "ICO", "49492a00*": "TIFF", "4d4d002a*": "TIFF", "504b4d20*": "PKM",
    "????????6674797061766966*": "AVIF", "????????66747970686569*": "HEIC",
    "????????667479706d696631*": "HEIF", "0000000c4a584c200d0a870a*": "JXL", "ff0a*": "JXL",
}
PATTERNS = [(re.compile(pattern[:-1].replace("?", ".")), fmt) for pattern, fmt in MAGIC.items()]


def sniff(header):
    raw = header[:32].hex()
    if raw.startswith("000001000000"):
        return None  # Empty icon directory, often a non-image binary.
    for pattern, fmt in PATTERNS:
        if pattern.match(raw):
            return fmt
    if re.match(rb'^(?:\xef\xbb\xbf)?\s*(?:<\?xml.*?\?>\s*)?(?:<!--.*?-->\s*)*<svg(?:\s|>)',
                header, re.I | re.S):
        return "SVG"
    return None


def local_files(root, skipped):
    def error(_):
        skipped["directory_unreadable"] += 1

    for folder, dirs, files in os.walk(root, onerror=error):
        dirs.sort()
        for name in sorted(files):
            path = Path(folder, name)
            if path.is_symlink() or not path.is_file():
                continue
            try:
                with path.open("rb") as f:
                    header = f.read(4096)
                    size = os.fstat(f.fileno()).st_size
                yield path, size, sniff(header)
            except OSError:
                skipped["unreadable"] += 1


def device_script(directory):
    root = Path(directory)
    if (not root.is_absolute() or ".." in root.parts or len(root.parts) < 3
            or not re.fullmatch(r"/[\w./+@ -]+", directory)):
        raise ValueError("앱 하위 절대 경로를 지정하세요. 셸 특수문자는 사용할 수 없습니다.")
    # Only a format label, size and path leave the device. Header bytes stay
    # inside the shell even for non-images. Files are arguments, never code.
    cases = "\n".join(f"{magic}) fmt={fmt};;" for magic, fmt in MAGIC.items())
    worker = r'''
for path do
    [ -f "$path" ] && [ ! -L "$path" ] || continue
    case "$path" in *'
'*) printf 'SKIP\n'; continue;; esac
    size=$(stat -c %s "$path" 2>/dev/null) || { printf 'SKIP\n'; continue; }
    fmt=-
    if [ "$probe" = 1 ]; then
        header=$(od -An -v -tx1 -N32 "$path" 2>/dev/null | tr -d ' \n')
        case "$header" in
        000001000000*) fmt=-;;
        CASES
        esac
    fi
    printf '%s\t%s\t%s\n' "$size" "$fmt" "$path"
done
'''.replace("CASES", cases)
    return (
        "probe=0; command -v od >/dev/null && command -v tr >/dev/null && "
        "od -An -v -tx1 -N32 /dev/null >/dev/null 2>&1 && probe=1; export probe; "
        "printf 'PROBE %s\\n' \"$probe\"; "
        f"find {shlex.quote(str(root))} -type f -exec sh -c {shlex.quote(worker)} sh '{{}}' + "
        "&& echo __IMAGE_TRACKER_OK__"
    )


def inventory(sdb, serial, directory, skipped):
    result = subprocess.run([sdb, "-s", serial, "shell", device_script(directory)], check=True,
                            text=True, errors="replace", capture_output=True, timeout=600)
    lines = result.stdout.splitlines()
    if not lines or lines[-1].strip() != "__IMAGE_TRACKER_OK__":
        raise ValueError("파일 목록 조회 실패. 기기 경로와 find 및 stat 지원을 확인하세요.")
    prefix = str(Path(directory)).rstrip("/") + "/"
    for line in lines[:-1]:
        if line == "PROBE 0":
            skipped["device_header_unavailable"] += 1
        elif line == "SKIP":
            skipped["device_unreadable"] += 1
        elif line != "PROBE 1":
            fields = line.split("\t", 2)
            if len(fields) == 3:
                size, fmt, path = fields
            else:
                size, _, path = line.partition(" ")
                fmt = "-"
            if size.isdecimal() and path.startswith(prefix) and fmt in ("-", *MAGIC.values()):
                yield path, int(size), None if fmt == "-" else fmt
            else:
                skipped["device_invalid_line"] += 1
