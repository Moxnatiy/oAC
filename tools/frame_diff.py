#!/usr/bin/env python3
"""Two frames of the same screen compared: ours against a capture of the original.

    tools/frame_diff.py <ours.png|bmp> <original.png|bmp> [--out diff.png] [--blocks N]
                        [--region NAME X0 Y0 X1 Y1]...

A capture with an ICC profile (macOS screenshots: Display P3) is converted to
sRGB first. Both are scaled to the smaller one's size if they differ. Prints the mean and
the largest per-channel difference, the share of pixels differing by more
than 8/255, and the bounding box of every region (on an N×N block grid)
where they differ — the places to look at. --out writes the difference
image, amplified ×4.
"""
import argparse

import numpy as np
from PIL import Image


def load(path):
    # A macOS screenshot carries the display's profile (Display P3); our
    # frames are the swapchain's bytes, sRGB. Convert to sRGB first.
    import io
    from PIL import ImageCms
    img = Image.open(path)
    icc = img.info.get("icc_profile")
    img = img.convert("RGB")
    if icc:
        src = ImageCms.ImageCmsProfile(io.BytesIO(icc))
        img = ImageCms.profileToProfile(img, src, ImageCms.createProfile("sRGB"), outputMode="RGB")
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("ours")
    ap.add_argument("original")
    ap.add_argument("--out")
    ap.add_argument("--blocks", type=int, default=32)
    ap.add_argument("--region", nargs=5, action="append", metavar=("NAME", "X0", "Y0", "X1", "Y1"),
                    help="also compare only this rectangle (inclusive pixels); repeatable")
    a = ap.parse_args()

    ours, orig = load(a.ours), load(a.original)
    if ours.size != orig.size:
        # A Retina capture is the back buffer doubled: BOX undoes that exactly.
        size = min(ours.size, orig.size)
        ours, orig = ours.resize(size, Image.BOX), orig.resize(size, Image.BOX)
    x = np.asarray(ours, dtype=np.int16)
    y = np.asarray(orig, dtype=np.int16)
    d = np.abs(x - y)
    w, h = ours.size
    print(f"size {w}x{h}")
    print(f"mean |d| {d.mean():.3f}, max {d.max()}, pixels > 8: {(d.max(axis=2) > 8).mean() * 100:.3f} %")
    # The background's colour, from the top-left corner.
    print(f"corner ours {tuple(x[4, 4])} original {tuple(y[4, 4])}")
    for name, x0, y0, x1, y1 in a.region or []:
        x0, y0, x1, y1 = int(x0), int(y0), int(x1), int(y1)
        r = d[y0:y1 + 1, x0:x1 + 1]
        print(f"region {name} [{x0},{y0}]-[{x1},{y1}]: mean |d| {r.mean():.3f}, max {r.max()}, "
              f"pixels > 8: {(r.max(axis=2) > 8).mean() * 100:.3f} %")

    mask = d.max(axis=2) > 8
    bh, bw = h // a.blocks, w // a.blocks
    hot = []
    for by in range(a.blocks):
        for bx in range(a.blocks):
            m = mask[by * bh:(by + 1) * bh, bx * bw:(bx + 1) * bw]
            if m.mean() > 0.001:
                ys, xs = np.nonzero(m)
                hot.append((bx * bw + xs.min(), by * bh + ys.min(), bx * bw + xs.max(), by * bh + ys.max(), m.sum()))
    print(f"differing blocks: {len(hot)}")
    for x0, y0, x1, y1, n in hot:
        print(f"  [{x0},{y0}]-[{x1},{y1}] {n} px")
    if a.out:
        Image.fromarray(np.clip(d * 4, 0, 255).astype(np.uint8)).save(a.out)


if __name__ == "__main__":
    main()
