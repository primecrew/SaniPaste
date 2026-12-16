#!/usr/bin/env python3
"""Draw the SaniPaste tray icon and write src/sanipaste.ico.

A clipboard with a check mark, in teal. No third-party image libraries.
"""

import struct
import sys
from pathlib import Path


def in_round_rect(px, py, x0, y0, x1, y1, radius):
    if px < x0 or px > x1 or py < y0 or py > y1:
        return False
    cx = min(max(px, x0 + radius), x1 - radius)
    cy = min(max(py, y0 + radius), y1 - radius)
    if (px < x0 + radius or px > x1 - radius) and (py < y0 + radius or py > y1 - radius):
        dx = px - cx
        dy = py - cy
        return dx * dx + dy * dy <= radius * radius
    return True


def dist_to_segment(px, py, ax, ay, bx, by):
    vx = bx - ax
    vy = by - ay
    wx = px - ax
    wy = py - ay
    length_sq = vx * vx + vy * vy
    if length_sq <= 1e-12:
        return (wx * wx + wy * wy) ** 0.5
    t = max(0.0, min(1.0, (wx * vx + wy * vy) / length_sq))
    dx = px - (ax + t * vx)
    dy = py - (ay + t * vy)
    return (dx * dx + dy * dy) ** 0.5


def color_at(px, py):
    """Return straight RGBA for a point in the unit square, y down."""
    teal = (15, 118, 110, 255)
    teal_dark = (17, 94, 89, 255)
    white = (255, 255, 255, 255)
    clear = (0, 0, 0, 0)

    body = in_round_rect(px, py, 0.14, 0.24, 0.86, 0.92, 0.10)
    page = in_round_rect(px, py, 0.22, 0.34, 0.78, 0.84, 0.06)
    clip = in_round_rect(px, py, 0.34, 0.08, 0.66, 0.34, 0.07)
    hole = in_round_rect(px, py, 0.42, 0.14, 0.58, 0.27, 0.045)

    color = clear
    if body:
        color = teal_dark
    if page:
        color = white
    # Check mark sits on the page, under the clip so the clip stays on top.
    thickness = 0.055
    on_check = min(
        dist_to_segment(px, py, 0.34, 0.58, 0.46, 0.72),
        dist_to_segment(px, py, 0.46, 0.72, 0.70, 0.46),
    ) <= thickness
    if on_check and page:
        color = teal
    if clip:
        color = teal
    if hole:
        color = white
    return color


def render(size):
    samples = 4
    pixels = bytearray(size * size * 4)
    for y in range(size):
        for x in range(size):
            accum = [0.0, 0.0, 0.0, 0.0]
            for sy in range(samples):
                for sx in range(samples):
                    px = (x + (sx + 0.5) / samples) / size
                    py = (y + (sy + 0.5) / samples) / size
                    r, g, b, a = color_at(px, py)
                    accum[0] += r * a
                    accum[1] += g * a
                    accum[2] += b * a
                    accum[3] += a
            count = samples * samples
            alpha = accum[3] / count
            if alpha <= 0.5:
                rgba = (0, 0, 0, 0)
            else:
                rgba = (
                    int(round(accum[0] / accum[3])),
                    int(round(accum[1] / accum[3])),
                    int(round(accum[2] / accum[3])),
                    int(round(alpha)),
                )
            i = (y * size + x) * 4
            pixels[i : i + 4] = bytes(rgba)
    return pixels


def dib_blob(size, rgba_top_down):
    xor_rows = []
    and_rows = []
    and_stride = ((size + 31) // 32) * 4
    for y in range(size - 1, -1, -1):
        row = bytearray()
        mask = bytearray(and_stride)
        for x in range(size):
            i = (y * size + x) * 4
            r, g, b, a = rgba_top_down[i : i + 4]
            row += bytes((b, g, r, a))
            if a < 128:
                mask[x // 8] |= 0x80 >> (x % 8)
        xor_rows.append(bytes(row))
        and_rows.append(bytes(mask))
    xor_bitmap = b"".join(xor_rows)
    and_bitmap = b"".join(and_rows)
    header = struct.pack(
        "<IiiHHIIiiII",
        40,
        size,
        size * 2,
        1,
        32,
        0,
        len(xor_bitmap),
        0,
        0,
        0,
        0,
    )
    return header + xor_bitmap + and_bitmap


def write_ico(path, sizes):
    images = [(size, render(size)) for size in sizes]
    blobs = [dib_blob(size, rgba) for size, rgba in images]
    count = len(blobs)
    offset = 6 + 16 * count
    entries = []
    for (size, _), blob in zip(images, blobs):
        entries.append(struct.pack("<BBBBHHII", size, size, 0, 0, 1, 32, len(blob), offset))
        offset += len(blob)
    data = struct.pack("<HHH", 0, 1, count) + b"".join(entries) + b"".join(blobs)
    path.write_bytes(data)
    return images


def ascii_preview(size, rgba):
    ramp = " .:-=+*#%@"
    lines = []
    for y in range(size):
        chars = []
        for x in range(size):
            i = (y * size + x) * 4
            r, g, b, a = rgba[i : i + 4]
            if a < 16:
                chars.append(".")
                continue
            lum = (0.21 * r + 0.72 * g + 0.07 * b) / 255.0
            # Teal reads as a mid tone; push opaque pixels up the ramp so the shape shows.
            shade = min(len(ramp) - 1, int(round((0.35 + 0.65 * lum) * a / 255.0 * (len(ramp) - 1))))
            chars.append(ramp[max(1, shade)])
        lines.append("".join(chars))
    return "\n".join(lines)


def main():
    root = Path(__file__).resolve().parents[1]
    out = root / "src" / "sanipaste.ico"
    images = write_ico(out, (16, 32, 48))
    print(f"wrote {out} ({out.stat().st_size} bytes)")
    if "--preview" in sys.argv:
        for size, rgba in images:
            print(f"\n{size}x{size}")
            print(ascii_preview(size, rgba))


if __name__ == "__main__":
    main()
