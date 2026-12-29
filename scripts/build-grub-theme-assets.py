#!/usr/bin/env python3
"""Build the static assets for the Fedora KWE Remix GRUB theme.

Run inside the devbox distrobox. Requires Pillow, fontTools and grub2-mkfont.
The generated files are checked into packages/fedora-kwe-remix-grub-theme/theme
so normal ISO/RPM builds do not need fontTools or image tooling.

Design: adaptation of Elegant GRUB2 Themes "Float, right, dark" with the
Fedora KWE Remix bridge wallpaper and a dark navy left panel.
"""
from __future__ import annotations

import math
import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

ROOT = Path(__file__).resolve().parent.parent
PKG = ROOT / "packages/fedora-kwe-remix-grub-theme"
THEME = PKG / "theme"
WALLPAPER = ROOT / "assets/wallpaper-default.png"
NOTO_VF = Path("/usr/share/fonts/google-noto-vf/NotoSans[wght].ttf")
FONT = str(NOTO_VF)

W, H = 2560, 1440
CHAMPAGNE = (246, 224, 190)
GOLD = (229, 179, 116)


def font(size: float, weight: int = 400) -> ImageFont.FreeTypeFont:
    f = ImageFont.truetype(FONT, int(round(size)))
    try:
        f.set_variation_by_axes([weight])
    except Exception:
        pass
    return f


def cover(img: Image.Image, w: int, h: int, fx: float = 0.5, fy: float = 0.5) -> Image.Image:
    r = max(w / img.width, h / img.height)
    nw, nh = math.ceil(img.width * r), math.ceil(img.height * r)
    resized = img.resize((nw, nh), Image.Resampling.LANCZOS)
    left = int(round((nw - w) * fx))
    top = int(round((nh - h) * fy))
    return resized.crop((left, top, left + w, top + h))


def lerp(a: tuple[int, ...], b: tuple[int, ...], t: float) -> tuple[int, ...]:
    return tuple(int(round(x + (y - x) * t)) for x, y in zip(a, b))


def interp_stops(stops: list[tuple[float, tuple[int, ...]]], t: float) -> tuple[int, ...]:
    if t <= stops[0][0]:
        return stops[0][1]
    for (pa, ca), (pb, cb) in zip(stops, stops[1:]):
        if t <= pb:
            return lerp(ca, cb, (t - pa) / max(1e-9, pb - pa))
    return stops[-1][1]


def gradient(w: int, h: int, stops: list[tuple[float, tuple[int, ...]]], horizontal: bool = True) -> Image.Image:
    img = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(img)
    n = w if horizontal else h
    for i in range(n):
        c = interp_stops(stops, i / max(1, n - 1))
        if horizontal:
            d.line([(i, 0), (i, h)], fill=c)
        else:
            d.line([(0, i), (w, i)], fill=c)
    return img


def blur_dim(img: Image.Image, radius: float, strength: float, tint=(9, 12, 24, 255)) -> Image.Image:
    blurred = img.filter(ImageFilter.GaussianBlur(radius)).convert("RGBA")
    dark = Image.new("RGBA", blurred.size, tint[:3] + (255,))
    out = Image.blend(blurred, dark, 1 - strength)
    out.putalpha(255)
    return out


def rounded_mask(size: tuple[int, int], radius: int) -> Image.Image:
    m = Image.new("L", size, 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, size[0] - 1, size[1] - 1), radius=radius, fill=255)
    return m


def paste_with_shadow(canvas: Image.Image, layer: Image.Image, xy: tuple[int, int], mask: Image.Image | None = None,
                      radius: int = 0, shadow: int = 42, shadow_alpha: int = 140, dy: int = 22) -> None:
    x, y = xy
    if mask is None:
        mask = rounded_mask(layer.size, radius) if radius else Image.new("L", layer.size, 255)
    sh = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    sh_mask = Image.new("L", canvas.size, 0)
    sh_mask.paste(mask, (x, y + dy))
    sh.putalpha(sh_mask.filter(ImageFilter.GaussianBlur(shadow)).point(lambda v: int(v * shadow_alpha / 255)))
    canvas.alpha_composite(sh)
    canvas.paste(layer, (x, y), mask)


def tracked_width(text: str, f: ImageFont.FreeTypeFont, tracking: float, draw: ImageDraw.ImageDraw) -> float:
    return sum(draw.textlength(ch, font=f) for ch in text) + tracking * max(0, len(text) - 1)


def draw_tracked(layer: Image.Image, xy: tuple[float, float], text: str, f: ImageFont.FreeTypeFont,
                 fill: tuple[int, ...], tracking: float = 0.0, shadow: bool = False) -> None:
    d = ImageDraw.Draw(layer)
    x = xy[0]
    if shadow:
        for ch in text:
            d.text((x + 2, xy[1] + 3), ch, font=f, fill=(0, 0, 0, 120))
            x += d.textlength(ch, font=f) + tracking
        x = xy[0]
    for ch in text:
        d.text((x, xy[1]), ch, font=f, fill=fill)
        x += d.textlength(ch, font=f) + tracking


def footer(canvas: Image.Image, x: int, y: int) -> None:
    d = ImageDraw.Draw(canvas)
    f = font(22, 500)
    f_key = font(22, 700)
    parts = [("Up/Down", "  Select"), ("Enter", "  Boot"), ("E", "  Edit"), ("C", "  Command line")]
    cur = x
    for i, (key, label) in enumerate(parts):
        d.text((cur, y), key, font=f_key, fill=(246, 224, 190, 235))
        cur += d.textlength(key, font=f_key) + 2
        d.text((cur, y), label, font=f, fill=(240, 235, 225, 155))
        cur += d.textlength(label, font=f) + 38
        if i != len(parts) - 1:
            d.line((cur - 19, y + 6, cur - 19, y + 28), fill=(255, 255, 255, 45), width=1)


def make_background(wall: Image.Image) -> Image.Image:
    c = blur_dim(cover(wall, W, H, 0.5, 0.5), 48, 0.36, tint=(8, 11, 24, 255))
    c.alpha_composite(gradient(W, H, [
        (0.0, (9, 13, 27, 250)),
        (0.43, (10, 14, 29, 247)),
        (0.58, (10, 14, 29, 208)),
        (0.72, (9, 12, 25, 72)),
        (0.86, (8, 11, 22, 0)),
    ]))
    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(glow).ellipse((-320, 280, 1350, 1280), fill=(35, 47, 88, 95))
    c.alpha_composite(glow.filter(ImageFilter.GaussianBlur(160)))

    card_x, card_y, card_w, card_h = 1284, 72, 1218, 1296
    card = cover(wall, card_w, card_h, 0.5, 0.49).convert("RGBA")
    card.alpha_composite(gradient(card_w, card_h, [
        (0.0, (8, 12, 24, 96)),
        (0.26, (8, 12, 24, 0)),
        (0.80, (8, 12, 24, 0)),
        (1.0, (8, 12, 24, 120)),
    ], horizontal=False))
    mask = rounded_mask((card_w, card_h), 62)
    paste_with_shadow(c, card, (card_x, card_y), mask=mask, shadow=52, shadow_alpha=160, dy=28)
    d = ImageDraw.Draw(c)
    d.rounded_rectangle((card_x, card_y, card_x + card_w - 1, card_y + card_h - 1), radius=62,
                        outline=(255, 255, 255, 55), width=2)

    # static brand block
    d = ImageDraw.Draw(c)
    d.rounded_rectangle((300, 172, 318, 190), radius=4, fill=CHAMPAGNE + (235,))
    draw_tracked(c, (336, 166), "FEDORA KWE REMIX", font(25, 650), (246, 232, 210, 225), tracking=4.2)
    draw_tracked(c, (337, 210), "FEDORA 45  ·  GRUB BOOT MENU", font(18, 500), (236, 228, 216, 135), tracking=2.8)

    # static menu heading and divider (the menu itself is drawn by GRUB)
    d = ImageDraw.Draw(c)
    f_label = font(21, 650)
    draw_tracked(c, (288, 508), "SELECT BOOT ENTRY", f_label, (241, 216, 180, 215), tracking=4.2)
    tw = tracked_width("SELECT BOOT ENTRY", f_label, 4.2, d)
    d.line((288 + tw + 24, 508 + 12, 288 + tw + 144, 508 + 12), fill=(241, 216, 180, 85), width=2)

    # static countdown bullet; GRUB draws the countdown text beside it
    d.ellipse((294, 1028, 306, 1040), fill=CHAMPAGNE + (230,))

    footer(c, 290, H - 88)
    # Add subtle deterministic per-pixel dithering before PNG quantization so
    # smooth dark gradients do not posterize into visible rings on GRUB.
    noise = Image.effect_noise((W, H), 1.0).convert("RGB")
    c = ImageChops.subtract(ImageChops.add(c.convert("RGB"), noise),
                            Image.new("RGB", (W, H), (128, 128, 128)))
    return c.convert("RGBA")


def make_selection_pixmaps() -> None:
    """Generate 9-slice selected-item pixmaps: west cap, stretchable center, east cap."""
    scale = 4
    h = 70
    w = 128
    sw, sh = w * scale, h * scale
    big = Image.new("RGBA", (sw, sh), (0, 0, 0, 0))
    # pill gradient across full width
    grad = gradient(sw, sh, [
        (0.0, (250, 225, 188, 255)),
        (0.55, (235, 193, 143, 255)),
        (1.0, (216, 165, 105, 255)),
    ])
    m = Image.new("L", (sw, sh), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, sw - 1, sh - 1), radius=19 * scale, fill=255)
    big.paste(grad, (0, 0), m)
    bd = ImageDraw.Draw(big)
    bd.rounded_rectangle((scale, scale, sw - 1 - scale, sh - 1 - scale), radius=18 * scale,
                         outline=(255, 247, 232, 175), width=2 * scale)
    bd.line((30 * scale, 4 * scale, sw - 30 * scale, 4 * scale), fill=(255, 255, 255, 105), width=2 * scale)
    small = big.resize((w, h), Image.Resampling.LANCZOS)
    # 9-slice layout: 32px west cap, stretchable 64px center, 32px east cap.
    small.crop((0, 0, 32, h)).save(THEME / "select_w.png", optimize=True)
    small.crop((32, 0, 96, h)).save(THEME / "select_c.png", optimize=True)
    small.crop((96, 0, 128, h)).save(THEME / "select_e.png", optimize=True)


def make_icons() -> None:
    """One neutral kernel icon, copied under common GRUB classes."""
    scale = 8
    S = 40
    big = Image.new("RGBA", (S * scale, S * scale), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    c = S * scale // 2
    r = 17 * scale
    d.ellipse((c - r, c - r, c + r, c + r), fill=(20, 19, 32, 255), outline=CHAMPAGNE + (255,), width=int(2.4 * scale))
    # simple four-point diamond in the center
    q = 6 * scale
    q2 = 2 * scale
    d.polygon([(c, c - q), (c + q2, c - q2), (c + q, c), (c + q2, c + q2),
               (c, c + q), (c - q2, c + q2), (c - q, c), (c - q2, c - q2)], fill=CHAMPAGNE + (255,))
    icon = big.resize((S, S), Image.Resampling.LANCZOS)
    names = ["unknown", "fedora", "linux", "os", "gnu-linux", "gnu", "rescue", "recovery",
             "uefi", "uefi-firmware", "efi", "firmware"]
    icons_dir = THEME / "icons"
    icons_dir.mkdir(parents=True, exist_ok=True)
    for name in names:
        icon.save(icons_dir / f"{name}.png", optimize=True)


def build_pf2_fonts() -> None:
    """Instantiate static weights from Noto Sans VF and convert them for GRUB."""
    fonts_dir = THEME
    fonts_dir.mkdir(parents=True, exist_ok=True)
    specs = [(400, 26, "NotoSans-Regular-26.pf2"), (400, 24, "NotoSans-Regular-24.pf2"),
             (700, 28, "NotoSans-Bold-28.pf2")]
    with tempfile.TemporaryDirectory(prefix="kwe-grub-fonts-") as td:
        cache: dict[int, Path] = {}
        for weight, _size, _out in specs:
            if weight in cache:
                continue
            f = TTFont(NOTO_VF)
            inst = instantiateVariableFont(f, {"wght": weight}, inplace=False, updateFontNames=True)
            path = Path(td) / f"NotoSans-{weight}.ttf"
            inst.save(path)
            cache[weight] = path
        for weight, size, out in specs:
            subprocess.run(
                ["grub2-mkfont", "-s", str(size), "-o", str(fonts_dir / out), str(cache[weight])],
                check=True,
            )
            print("font", out, (fonts_dir / out).stat().st_size)


def main() -> None:
    THEME.mkdir(parents=True, exist_ok=True)
    wall = Image.open(WALLPAPER).convert("RGB")
    if wall.size != (W, H):
        wall = cover(wall, W, H)
    bg = make_background(wall).convert("RGB")
    bg.save(THEME / "background.png", optimize=True)
    print("background", THEME / "background.png", (THEME / "background.png").stat().st_size)
    make_selection_pixmaps()
    make_icons()
    build_pf2_fonts()
    print("theme assets built in", THEME)


if __name__ == "__main__":
    main()
