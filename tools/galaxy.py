"""Build the offline Milky Way atlas from NASA SVS Deep Star Maps 2020.

Run python tools/galaxy.py starmap_2020_8k.exr with OpenEXR, numpy and Pillow.
Source and credit in README.md. The application only needs the generated JPEG.
"""
import sys
from pathlib import Path

import numpy as np
import OpenEXR
from PIL import Image, ImageFilter

# Match space::Galaxy. Each square includes eight pixels of adjacent sky on
# all sides so that filtering and mipmaps do not sample unrelated faces.
size, border = 1360, 8
image = OpenEXR.File(sys.argv[1]).channels()['RGB'].pixels.astype(np.float32)
height, width, _ = image.shape
assert (height, width) == (4096, 8192)


def sample(face, u, v):
    # Face order +X, +Y, +Z, -X, -Y, -Z. The source has RA 0 at its centre.
    n = 1 if face < 3 else -1
    x, y, z = [(n, u, v), (v, n, u), (u, v, n)][face % 3]
    lon = (.5 - np.arctan2(y, x) / (2 * np.pi)) * width - .5
    lat = (.5 - np.arctan2(z, np.hypot(x, y)) / np.pi) * height - .5
    lat = np.clip(lat, 0, height - 1.001)
    i, j = np.floor(lon).astype(int), np.floor(lat).astype(int)
    a, b = (lon - i)[..., None], (lat - j)[..., None]
    k = (i + 1) % width
    return ((1-b) * ((1-a)*image[j, i] + a*image[j, k])
            + b * ((1-a)*image[j+1, i] + a*image[j+1, k]))


def blur(field, radius):
    channel = Image.fromarray(np.clip(field, 0, 255).astype('uint8'))
    return np.asarray(channel.filter(ImageFilter.GaussianBlur(radius)), dtype=np.float32)


def develop(rgb):
    # Separate diffuse light from point sources. Keep a cool sky behind the
    # overlays, with some of the original colour of the brightest stars.
    y = rgb.mean(axis=2)
    dust = blur(y * 9000, 2.5)
    cloud = (np.maximum(dust - 8, 0) / 155) ** .94
    stars = np.maximum(0, (y - dust / 9000) * 2.1) ** .96
    halo = blur(stars * 255, 1.2)
    output = np.empty_like(rgb)
    for i, (base, tint, white) in enumerate(((3, 40, .83), (7, 46, .91), (17, 71, 1))):
        color = rgb[:, :, i] / np.maximum(y, .001)
        output[:, :, i] = (base + cloud * tint + halo * white * .95
                           + stars * 240 * (.6 * white + .4 * color))
    return Image.fromarray(np.clip(output, 0, 255).astype('uint8'))


atlas = Image.new('RGB', (3 * size, 2 * size))
for face in range(6):
    pixels = np.zeros((size, size, 3), dtype=np.float32)
    for row in range(0, size, 80):
        v, u = np.mgrid[row:row+80, :size]
        for dx in (.25, .75):
            for dy in (.25, .75):
                pixels[row:row+80] += .25 * sample(face, (u + dx - size / 2) / (size / 2 - border),
                                                   (v + dy - size / 2) / (size / 2 - border))
    atlas.paste(develop(pixels), ((face % 3) * size, (face // 3) * size))
atlas.save(Path(__file__).resolve().parents[1] / 'assets/galaxy.jpg', quality=96, subsampling=0, optimize=True)
