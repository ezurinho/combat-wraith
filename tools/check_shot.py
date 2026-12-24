"""Render the menu with the software backend and prove the PNG has content.

A blank or one-colour image means the draw list never reached the rasterizer.
The fixture is a reference, not a pixel-exact lock: font hinting differs by a
pixel between machines, so the test allows a small mean difference.
"""

import struct
import subprocess

NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
import sys
import tempfile
import zlib
from pathlib import Path

FIXTURE = Path(__file__).resolve().parent.parent / "tests" / "fixtures" / "menu-720x680.png"


def read_png(path):
    data = Path(path).read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    pos = 8
    width = height = 0
    packed = bytearray()
    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            width, height, depth, color = struct.unpack(">IIBB", body[:10])
            if depth != 8 or color != 6:
                raise ValueError("expected 8-bit RGBA")
        elif kind == b"IDAT":
            packed.extend(body)
        elif kind == b"IEND":
            break
    raw = zlib.decompress(bytes(packed))
    stride = width * 4
    pixels = bytearray(width * height * 4)
    prev = bytearray(stride)
    for y in range(height):
        start = y * (stride + 1)
        method = raw[start]
        row = bytearray(raw[start + 1:start + 1 + stride])
        for i in range(stride):
            left = row[i - 4] if i >= 4 else 0
            up = prev[i]
            corner = prev[i - 4] if i >= 4 else 0
            if method == 1:
                row[i] = (row[i] + left) & 0xFF
            elif method == 2:
                row[i] = (row[i] + up) & 0xFF
            elif method == 3:
                row[i] = (row[i] + (left + up) // 2) & 0xFF
            elif method == 4:
                estimate = left + up - corner
                pa, pb, pc = abs(estimate - left), abs(estimate - up), abs(estimate - corner)
                predictor = left if pa <= pb and pa <= pc else (up if pb <= pc else corner)
                row[i] = (row[i] + predictor) & 0xFF
        pixels[y * stride:(y + 1) * stride] = row
        prev = row
    return width, height, pixels


def main():
    if len(sys.argv) != 3:
        print("usage: check_shot.py <combat-wraith-menu> <out.png>")
        return 2
    binary, out = sys.argv[1], sys.argv[2]
    # A page token must be a whole number in range: `abc` used to parse as 0,
    # so a typo wrote a valid-looking screenshot of the wrong page.
    rejected = subprocess.run([binary, "--shot", out, "--page", "abc"],
                              capture_output=True, text=True, creationflags=NO_WINDOW)
    if rejected.returncode == 0:
        raise AssertionError("--page abc exited 0; it must be rejected")
    # An output path in a missing folder must name the cause. A bare
    # "could not write" leaves the user to guess whether the path or the
    # folder is wrong.
    with tempfile.TemporaryDirectory() as folder:
        missing = Path(folder) / "missing" / "menu.png"
        failed = subprocess.run([binary, "--shot", str(missing)],
                                capture_output=True, text=True, creationflags=NO_WINDOW)
        message = (failed.stdout + failed.stderr).lower()
        if failed.returncode == 0:
            raise AssertionError("a missing output folder exited 0")
        if "folder" not in message:
            raise AssertionError(f"the write error does not name the folder: {message.strip()}")
    subprocess.run([binary, "--shot", out], check=True, creationflags=NO_WINDOW)
    width, height, pixels = read_png(out)
    assert (width, height) == (720, 680), (width, height)

    colours = {bytes(pixels[i:i + 4]) for i in range(0, len(pixels), 4)}
    if len(colours) < 40:
        raise AssertionError(f"menu shot has only {len(colours)} colours; it is blank")

    if FIXTURE.exists():
        fw, fh, fixture = read_png(FIXTURE)
        assert (fw, fh) == (width, height), "fixture size differs"
        total = sum(abs(a - b) for a, b in zip(pixels, fixture)) / len(pixels)
        if total > 10:
            raise AssertionError(f"menu shot differs from the fixture by {total:.1f} levels")
        print(f"menu shot: {width}x{height}, {len(colours)} colours, {total:.1f} mean difference")
    else:
        print(f"menu shot: {width}x{height}, {len(colours)} colours, no fixture")

    # A narrow window must show the whole menu with a margin, not the middle
    # of a 572 px panel cut at both sides. The background is (12, 13, 16).
    narrow = str(Path(tempfile.gettempdir()) / "combat-wraith-menu-390.png")
    run = subprocess.run([binary, "--shot", narrow, "--width", "390",
                          "--height", "844"], capture_output=True, text=True,
                         creationflags=NO_WINDOW)
    if run.returncode != 0:
        raise AssertionError("narrow shot failed: %s" % run.stdout)
    nw, nh, npixels = read_png(narrow)
    if (nw, nh) != (390, 844):
        raise AssertionError("narrow shot is %dx%d" % (nw, nh))
    for y in range(nh):
        for x in list(range(8)) + list(range(nw - 8, nw)):
            base = (y * nw + x) * 4
            if tuple(npixels[base:base + 3]) != (12, 13, 16):
                raise AssertionError("narrow shot touches the edge at %d,%d" % (x, y))
    Path(narrow).unlink(missing_ok=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
