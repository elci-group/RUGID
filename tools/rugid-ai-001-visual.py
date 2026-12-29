#!/usr/bin/env python3
"""Rasterize the three native SVG captures and check held-out sample positions."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops

engine = Path(sys.argv[1]).resolve()
fixture = Path(__file__).resolve().parents[1] / "demos/assets/doorway.rugid-boxes"
with tempfile.TemporaryDirectory(prefix="rugid-visual-") as work:
    root = Path(work)
    vault = root / "vault"
    manifest = subprocess.check_output([engine, "cook", fixture, vault], text=True).strip()
    env = dict(os.environ, XDG_CACHE_HOME=str(root/"cache"), XDG_CONFIG_HOME=str(root/"config"))
    images = []
    for lod, panel in [("fine", "open"), ("coarse", "open"), ("coarse", "present")]:
        out = root / f"{lod}-{panel}.svg"
        png = out.with_suffix(".png")
        subprocess.run([engine, "render", vault, manifest, lod, panel, out], check=True)
        subprocess.run(["inkscape", out, "-w", "800", "-h", "700", "--export-type=png",
                        f"--export-filename={png}"], env=env, check=True, capture_output=True)
        with Image.open(png) as image:
            images.append(image.convert("RGB"))
    fine, coarse, present = images
    points = [(400,410), (540,410), (400,142), (670,410)]
    expected = [(16,29,42), (164,189,193), (164,189,193), (16,29,42)]
    for peer in (fine, coarse):
        assert [peer.getpixel(p) for p in points] == expected
    assert present.getpixel(points[0]) == (204,130,67)
    diff = ImageChops.difference(fine, coarse)
    pixels = diff.get_flattened_data() if hasattr(diff,"get_flattened_data") else diff.getdata()
    changed = sum(px != (0,0,0) for px in pixels)
    # Allow tiny rasterizer edge-rounding differences but detect silhouette regression.
    assert changed <= 100
    print(json.dumps({"manifest":manifest,"pixels":800*700,"lod_changed_pixels":changed,
                      "open_positions":points,"open_rgb":expected,"panel_rgb":present.getpixel(points[0])}))
