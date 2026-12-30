#!/usr/bin/env python3
"""Build the static assets for the Fedora KWEEMIX GRUB theme.

Run inside the devbox distrobox. Requires Pillow, fontTools and grub2-mkfont.
The generated files are checked into packages/fedora-kwe-remix-grub-theme/theme
so normal ISO/RPM builds do not need fontTools or image tooling.

Design: adaptation of the Modern Design Theme Set by vinceliuice
(https://github.com/vinceliuice/grub2-themes), inspired by the Modern preview
in Jacksaur/Gorgeous-GRUB: flat dark background, angular folded ribbons, a
clean centered boot menu with a rounded dark selection pill, minimal monochrome
markers and compact key hints. Recoloured for Fedora KWEEMIX with slate
blue, warm rose and champagne tones from the remix wallpaper.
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
S = 2  # supersampling for masks, text and vector shapes

# Palette sampled from the remix wallpaper: moonlit slate water, warm cream
# sunset, dusty rose and deep plum shadows.
BG_TOP = (18, 28, 39)
BG_MID = (14, 22, 32)
BG_BOTTOM = (9, 14, 22)
SLATE_LIGHT = (63, 88, 108)
SLATE_DARK = (23, 38, 52)
SILVER_LIGHT = (240, 232, 218)
SILVER_DARK = (150, 170, 188)
ROSE_CREAM = (244, 218, 196)
ROSE_MID = (211, 158, 138)
ROSE_LOW = (152, 99, 98)
PLUM_DARK = (82, 50, 60)
CHAMPAGNE = (244, 226, 202)
INK = (9, 14, 22)


def font(size: float, weight: int = 400) -> ImageFont.FreeTypeFont:
    f = ImageFont.truetype(FONT, int(round(size)))
    try:
        f.set_variation_by_axes([weight])
    except Exception:
        pass
    return f


def lerp(a: tuple[int, ...], b: tuple[int, ...], t: float) -> tuple[int, ...]:
    return tuple(int(round(x + (y - x) * t)) for x, y in zip(a, b))


def interp_stops(stops: list[tuple[float, tuple[int, ...]]], t: float) -> tuple[int, ...]:
    if t <= stops[0][0]:
        return stops[0][1]
    for (pa, ca), (pb, cb) in zip(stops, stops[1:]):
        if t <= pb:
            return lerp(ca, cb, (t - pa) / max(1e-9, pb - pa))
    return stops[-1][1]


def linear_gradient(
    p0: tuple[float, float],
    p1: tuple[float, float],
    stops: list[tuple[float, tuple[int, ...]]],
    w: int = W,
    h: int = H,
) -> Image.Image:
    """Smooth linear gradient rendered small and scaled up (no banding)."""
    gw, gh = 320, 180
    dx, dy = p1[0] - p0[0], p1[1] - p0[1]
    denom = dx * dx + dy * dy
    data: list[tuple[int, int, int]] = []
    for y in range(gh):
        py = (y + 0.5) * h / gh
        for x in range(gw):
            px = (x + 0.5) * w / gw
            t = ((px - p0[0]) * dx + (py - p0[1]) * dy) / denom if denom else 0.0
            c = interp_stops(stops, max(0.0, min(1.0, t)))
            data.append((c[0], c[1], c[2]))
    small = Image.new("RGB", (gw, gh))
    small.putdata(data)
    return small.resize((w, h), Image.Resampling.BICUBIC)


def poly_mask(points: list[tuple[float, float]], blur: float = 0.0) -> Image.Image:
    m = Image.new("L", (W * S, H * S), 0)
    ImageDraw.Draw(m).polygon([(x * S, y * S) for x, y in points], fill=255)
    m = m.resize((W, H), Image.Resampling.LANCZOS)
    if blur:
        m = m.filter(ImageFilter.GaussianBlur(blur))
    return m


def scaled_mask(mask: Image.Image, opacity: int) -> Image.Image:
    if opacity >= 255:
        return mask
    return mask.point(lambda v: int(v * opacity / 255))


def band(c0: int, c1: int) -> list[tuple[float, float]]:
    """Diagonal band between x+y=c0 and x+y=c1 (top edge to left edge)."""
    return [(c0, 0), (c1, 0), (0, c1), (0, c0)]


def paste_shape(
    canvas: Image.Image,
    points: list[tuple[float, float]],
    p0: tuple[float, float],
    p1: tuple[float, float],
    stops: list[tuple[float, tuple[int, ...]]],
    opacity: int = 255,
    shadow: tuple[float, float, float, int] | None = None,
) -> None:
    if shadow is not None:
        dx, dy, blur, alpha = shadow
        sm = poly_mask([(x + dx, y + dy) for x, y in points], blur)
        canvas.paste(INK, (0, 0), scaled_mask(sm, alpha))
    mask = scaled_mask(poly_mask(points), opacity)
    grad = linear_gradient(p0, p1, stops)
    canvas.paste(grad, (0, 0), mask)


def tracked_width(text: str, f: ImageFont.FreeTypeFont, tracking: float, draw: ImageDraw.ImageDraw) -> float:
    return sum(draw.textlength(ch, font=f) for ch in text) + tracking * max(0, len(text) - 1)


def draw_tracked(draw: ImageDraw.ImageDraw, xy: tuple[float, float], text: str,
                 f: ImageFont.FreeTypeFont, fill: tuple[int, ...], tracking: float = 0.0) -> None:
    x = xy[0]
    for ch in text:
        draw.text((x, xy[1]), ch, font=f, fill=fill)
        x += draw.textlength(ch, font=f) + tracking


def star_points(cx: float, cy: float, outer: float, inner: float, points: int = 4) -> list[tuple[float, float]]:
    pts: list[tuple[float, float]] = []
    for i in range(points * 2):
        r = outer if i % 2 == 0 else inner
        a = -math.pi / 2 + i * math.pi / points
        pts.append((cx + math.cos(a) * r, cy + math.sin(a) * r))
    return pts


def make_overlay() -> Image.Image:
    """Draw brand overline and footer key hints at supersampled resolution."""
    layer = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)

    # Brand overline aligned with the boot menu column (left = 30% = 768px).
    bx, by = 768 * S, 396 * S
    d.polygon(star_points(bx + 10 * S, by + 16 * S, 11 * S, 3.6 * S), fill=CHAMPAGNE + (235,))
    draw_tracked(d, (bx + 32 * S, by), "FEDORA KWEEMIX", font(25 * S, 650),
                 (246, 238, 228, 238), tracking=4.2 * S)
    draw_tracked(d, (bx + 33 * S, by + 43 * S), "FEDORA 45  ·  GRUB BOOT MENU", font(17 * S, 500),
                 (166, 184, 200, 195), tracking=2.8 * S)

    # Centered key hints below the timeout label (Modern preview style).
    groups = [("↑/↓", "Select"), ("Enter", "Boot"), ("E", "Edit"), ("C", "Command line")]
    f_key = font(20 * S, 650)
    f_label = font(21 * S, 400)
    key_pad_x, key_h, key_gap, group_gap = 12 * S, 38 * S, 10 * S, 36 * S
    metrics = []
    total = 0.0
    for key, label in groups:
        kw = d.textlength(key, font=f_key)
        lw = d.textlength(label, font=f_label)
        box_w = kw + key_pad_x * 2
        metrics.append((key, label, box_w, lw))
        total += box_w + key_gap + lw
    total += group_gap * (len(groups) - 1)
    x = (W * S - total) / 2
    y = 1248 * S
    for i, (key, label, box_w, lw) in enumerate(metrics):
        d.rounded_rectangle((x, y, x + box_w, y + key_h), radius=8 * S,
                            fill=(255, 255, 255, 16), outline=(255, 255, 255, 46), width=1 * S)
        d.text((x + key_pad_x, y + (key_h - 20 * S) / 2 - 2 * S), key, font=f_key, fill=(240, 232, 219, 235))
        d.text((x + box_w + key_gap, y + (key_h - 21 * S) / 2 - 2 * S), label, font=f_label,
               fill=(166, 182, 198, 205))
        x += box_w + key_gap + lw + group_gap

    return layer.resize((W, H), Image.Resampling.LANCZOS)


def make_background() -> Image.Image:
    canvas = linear_gradient((0, 0), (0, H), [
        (0.0, BG_TOP),
        (0.55, BG_MID),
        (1.0, BG_BOTTOM),
    ]).convert("RGBA")

    # Soft moonlit glow in the upper right, echoing the wallpaper moon.
    glow = Image.new("L", (W, H), 0)
    gd = ImageDraw.Draw(glow)
    gd.ellipse((W * 0.62, -H * 0.22, W * 1.02, H * 0.42), fill=70)
    glow = glow.filter(ImageFilter.GaussianBlur(180))
    canvas.paste((52, 78, 98), (0, 0), glow)

    # Angular folded slate bands descending from the top edge to the left edge.
    paste_shape(canvas, band(820, 1180), (820, 0), (0, 1180), [
        (0.0, (46, 66, 84)),
        (0.55, (28, 44, 60)),
        (1.0, (17, 28, 40)),
    ], opacity=230, shadow=(26, 30, 34, 90))
    paste_shape(canvas, band(590, 690), (590, 0), (0, 690), [
        (0.0, (72, 98, 118)),
        (1.0, (35, 54, 72)),
    ], opacity=235)
    # Crisp silver highlight along the upper edge of the slate ribbon.
    paste_shape(canvas, band(566, 592), (566, 0), (0, 592), [
        (0.0, SILVER_LIGHT),
        (0.55, (214, 214, 208)),
        (1.0, SILVER_DARK),
    ], opacity=245)
    paste_shape(canvas, band(642, 650), (642, 0), (0, 650), [
        (0.0, (196, 208, 218)),
        (1.0, (106, 130, 148)),
    ], opacity=150)

    # Warm folded accent wedge on the left, mirroring Modern's large triangle.
    wedge = [(0, 420), (508, 468), (0, 1440)]
    paste_shape(canvas, wedge, (508, 468), (0, 1440), [
        (0.0, (248, 224, 202)),
        (0.18, (232, 186, 158)),
        (0.45, (199, 139, 127)),
        (0.72, (143, 86, 95)),
        (1.0, (68, 42, 58)),
    ], shadow=(24, 18, 28, 105))
    # Top lip highlight gives the wedge a folded-paper edge.
    paste_shape(canvas, [(0, 420), (508, 468), (486, 520), (0, 486)], (508, 468), (0, 486), [
        (0.0, (255, 244, 230)),
        (1.0, (224, 186, 160)),
    ], opacity=205)
    # Shadow fold under the lip.
    paste_shape(canvas, [(0, 486), (486, 520), (455, 565), (0, 535)], (486, 520), (0, 535), [
        (0.0, (124, 78, 80)),
        (1.0, (82, 50, 60)),
    ], opacity=130)

    # Subtle vertical vignette keeps the menu area calm and readable.
    vignette = Image.new("L", (W, H), 0)
    vd = ImageDraw.Draw(vignette)
    vd.rectangle((0, 0, W, H), fill=255)
    vd.ellipse((-W * 0.25, -H * 0.35, W * 1.25, H * 1.35), fill=0)
    vignette = vignette.filter(ImageFilter.GaussianBlur(160))
    canvas.paste(INK, (0, 0), scaled_mask(vignette, 120))

    canvas.alpha_composite(make_overlay())

    # Deterministic per-pixel dithering before PNG quantization prevents
    # smooth dark gradients from posterizing into visible rings on GRUB.
    noise = Image.effect_noise((W, H), 1.0).convert("RGB")
    rgb = ImageChops.add(canvas.convert("RGB"), noise, 1.0, -128)
    return rgb.convert("RGBA")


def make_selection_pixmaps() -> None:
    """Generate 9-slice selected-item pixmaps: west cap, stretchable center, east cap."""
    scale = 4
    h, w = 70, 128
    sw, sh = w * scale, h * scale
    big = Image.new("RGBA", (sw, sh), (0, 0, 0, 0))
    # Vertical slate gradient, uniform across x for clean 9-slice stretching.
    grad = Image.new("RGBA", (sw, sh))
    gd = ImageDraw.Draw(grad)
    stops = [
        (0.0, (73, 87, 104, 255)),
        (0.48, (55, 68, 84, 255)),
        (1.0, (43, 54, 68, 255)),
    ]
    for y in range(sh):
        c = interp_stops(stops, y / max(1, sh - 1))
        gd.line([(0, y), (sw, y)], fill=c)
    m = Image.new("L", (sw, sh), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, sw - 1, sh - 1), radius=18 * scale, fill=255)
    big.paste(grad, (0, 0), m)
    bd = ImageDraw.Draw(big)
    bd.rounded_rectangle((scale, scale, sw - 1 - scale, sh - 1 - scale), radius=17 * scale,
                         outline=(255, 255, 255, 46), width=2 * scale)
    bd.line((22 * scale, 3 * scale, sw - 22 * scale, 3 * scale), fill=(255, 255, 255, 22), width=2 * scale)
    small = big.resize((w, h), Image.Resampling.LANCZOS)
    small.crop((0, 0, 32, h)).save(THEME / "select_w.png", optimize=True)
    small.crop((32, 0, 96, h)).save(THEME / "select_c.png", optimize=True)
    small.crop((96, 0, 128, h)).save(THEME / "select_e.png", optimize=True)


def make_icons() -> None:
    """One minimal monochrome four-point marker, copied under common GRUB classes."""
    scale = 8
    size = 32
    big = Image.new("RGBA", (size * scale, size * scale), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    c = size * scale / 2
    d.polygon(star_points(c, c, 10.5 * scale, 3.1 * scale), fill=(243, 234, 222, 255))
    icon = big.resize((size, size), Image.Resampling.LANCZOS)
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
    bg = make_background().convert("RGB")
    bg.save(THEME / "background.png", optimize=True)
    print("background", THEME / "background.png", (THEME / "background.png").stat().st_size)
    make_selection_pixmaps()
    make_icons()
    build_pf2_fonts()
    print("theme assets built in", THEME)


if __name__ == "__main__":
    main()
