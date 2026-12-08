"""Makes the "photographed" QR fixtures from clean codes.

Usage: python -I make_photos.py <dir with link.png, upi.png, wifi.png>

Each clean code is pasted on a textured background, tilted in perspective,
blurred, given sensor noise and passed through JPEG at quality 40, then saved
as PNG (the decoder service only reads PNG). photo_none.png is the same
treatment with no code, the negative control. Deterministic: fixed seeds.
"""
import io
import random
import sys
from pathlib import Path

from PIL import Image, ImageFilter

OUT = Path(__file__).resolve().parent


def background(w, h, rng):
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        for x in range(w):
            v = 150 + int(40 * ((x // 23 + y // 31) % 2)) + rng.randint(-12, 12)
            px[x, y] = (v, v - 8, v - 20)
    return img


def perspective_coeffs(src, dst):
    # Solves for the 8 coefficients PIL's PERSPECTIVE transform wants
    # (mapping output points back to input points).
    import numpy as np
    rows = []
    for (x, y), (u, v) in zip(dst, src):
        rows.append([x, y, 1, 0, 0, 0, -u * x, -u * y])
        rows.append([0, 0, 0, x, y, 1, -v * x, -v * y])
    a = np.array(rows, dtype=float)
    b = np.array([c for p in src for c in p], dtype=float)
    return np.linalg.solve(a, b).tolist()


def photograph(code, seed):
    rng = random.Random(seed)
    w, h = 720, 720
    img = background(w, h, rng)
    if code is not None:
        code = code.convert("RGB").resize((420, 420), Image.NEAREST)
        img.paste(code, (150, 150))
    # Tilt: the code's square becomes a trapezoid, as from a phone held at an
    # angle above the table.
    src = [(0, 0), (w, 0), (w, h), (0, h)]
    dst = [(60, 40), (w - 20, 90), (w - 70, h - 30), (10, h - 60)]
    img = img.transform((w, h), Image.PERSPECTIVE,
                        perspective_coeffs(src, dst), Image.BILINEAR,
                        fillcolor=(120, 112, 100))
    img = img.filter(ImageFilter.GaussianBlur(1.4))
    px = img.load()
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            n = rng.randint(-18, 18)
            px[x, y] = (max(0, min(255, r + n)), max(0, min(255, g + n)),
                        max(0, min(255, b + n)))
    jpeg = io.BytesIO()
    img.save(jpeg, "JPEG", quality=40)
    return Image.open(io.BytesIO(jpeg.getvalue())).convert("RGB")


def main():
    src = Path(sys.argv[1])
    for i, name in enumerate(["link", "upi", "wifi"]):
        photograph(Image.open(src / f"{name}.png"), seed=100 + i).save(
            OUT / f"photo_{name}.png", optimize=True)
    photograph(None, seed=99).save(OUT / "photo_none.png", optimize=True)


if __name__ == "__main__":
    main()
