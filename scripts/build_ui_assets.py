#!/usr/bin/env python3
"""Generate clean-room UI assets for OrigamiKing v0.1.0:
1. SIL OFL Nunito Bold MFNT bitmap font atlas (package/dualscreen/ui/nunito_bold.{mfnt,png})
   - Zero TTFs bundled in package/; uses local/tools/fonts/Nunito-Variable.ttf at build time only.
   - Format matches Eden Duo's Core::Mods::ModRuntime::ParseMfnt() in engine_mercury.cpp.
2. Clean-room 4x-supersampled 9-slice rounded-rect/bar white PNG templates
   (package/dualscreen/ui/*.png) tinted dynamically by manifest.json.
"""

from __future__ import annotations

import math
import struct
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

REPO_ROOT = Path(__file__).resolve().parent.parent
FONT_TTF = REPO_ROOT / "local" / "tools" / "fonts" / "Nunito-Variable.ttf"
OUT_DIR = REPO_ROOT / "package" / "dualscreen" / "ui"


def build_mfnt_atlas(
    ttf_path: Path,
    out_mfnt: Path,
    out_png: Path,
    target_cap_px: int = 40,
    weight: int = 750,
) -> None:
    """Render printable ASCII (0x20..0x7E) into a white-RGBA PNG atlas + MFNT metrics table."""
    if not ttf_path.is_file():
        raise FileNotFoundError(f"Missing build-time OFL font: {ttf_path}")

    # Pick font_size so capital 'H' ink height closely matches target_cap_px
    def load_font(sz: int) -> ImageFont.FreeTypeFont:
        f = ImageFont.truetype(str(ttf_path), size=sz)
        try:
            f.set_variation_by_axes([weight])
        except Exception:
            try:
                f.set_variation_by_name("Bold")
            except Exception:
                pass
        return f

    best_sz = round(target_cap_px / 0.71)
    for sz in range(best_sz - 6, best_sz + 8):
        f = load_font(sz)
        bb = f.getbbox("H", anchor="ls")
        h_cap = bb[3] - bb[1]
        if abs(h_cap - target_cap_px) <= 1:
            best_sz = sz
            break

    font = load_font(best_sz)
    h_bb = font.getbbox("H", anchor="ls")
    cap_height = h_bb[3] - h_bb[1]
    print(f"[font] Nunito weight={weight} size={best_sz}px -> cap_height={cap_height}px (target {target_cap_px}px)")

    # Printable ASCII 0x20 (' ') .. 0x7E ('~') + bullet (U+2022) + infinity (U+221E)
    codepoints = list(range(0x20, 0x7F)) + [0x2022, 0x221E]
    pad = 3
    cell_renders: list[tuple[int, Image.Image | None, int, int, int, int, int]] = []

    for cp in codepoints:
        ch = chr(cp)
        adv = max(1, int(round(font.getlength(ch))))
        if cp == 0x20:
            cell_renders.append((cp, None, 0, 0, 0, 0, adv))
            continue

        # Render onto a generous temporary mask anchored on baseline (anchor="ls")
        tmp_w = max(adv + 48, 96)
        tmp_h = best_sz * 2 + 32
        base_x = 24
        base_y = best_sz + 16
        mask = Image.new("L", (tmp_w, tmp_h), 0)
        draw = ImageDraw.Draw(mask)
        draw.text((base_x, base_y), ch, fill=255, font=font, anchor="ls")

        bbox = mask.getbbox()
        if bbox is None:
            cell_renders.append((cp, None, 0, 0, 0, 0, adv))
            continue

        x0, y0, x1, y1 = bbox
        gw = x1 - x0
        gh = y1 - y0
        crop = mask.crop(bbox)
        bearing_x = x0 - base_x
        bearing_y = base_y - y0
        cell_renders.append((cp, crop, gw, gh, bearing_x, bearing_y, adv))

    # Shelf-pack into a compact atlas width=512
    atlas_w = 512
    cur_x = pad
    cur_y = pad
    row_h = 0
    placements: list[tuple[int, int, int, int, int, int, int]] = []

    # Record 0 = notdef (empty)
    placements.append((0, 0, 0, 0, 0, 0, int(round(cap_height * 0.5))))

    packed_glyphs: list[tuple[int, int, Image.Image]] = []
    for cp, crop, gw, gh, bx, by, adv in cell_renders:
        if crop is None or gw == 0 or gh == 0:
            placements.append((0, 0, 0, 0, 0, 0, adv))
            continue
        if cur_x + gw + pad > atlas_w:
            cur_x = pad
            cur_y += row_h + pad
            row_h = 0
        packed_glyphs.append((cur_x, cur_y, crop))
        placements.append((cur_x, cur_y, gw, gh, bx, by, adv))
        cur_x += gw + pad
        row_h = max(row_h, gh)

    atlas_h = cur_y + row_h + pad
    # Round height up to multiple of 16 for clean texture dimensions
    atlas_h = ((atlas_h + 15) // 16) * 16

    alpha_img = Image.new("L", (atlas_w, atlas_h), 0)
    for gx, gy, crop in packed_glyphs:
        alpha_img.paste(crop, (gx, gy))

    # White RGB + alpha coverage so DrawImageRegion tinting colors glyphs accurately
    white = Image.new("L", (atlas_w, atlas_h), 255)
    rgba = Image.merge("RGBA", (white, white, white, alpha_img))
    out_png.parent.mkdir(parents=True, exist_ok=True)
    rgba.save(out_png, optimize=True)

    # Write MFNT binary matching ModRuntime::ParseMfnt() (engine_mercury.cpp:204-236)
    first_offset = 0x60
    count = len(placements)
    header = bytearray(first_offset)
    header[0:4] = b"MFNT"
    struct.pack_into("<I", header, 0x1C, cap_height)
    struct.pack_into("<I", header, 0x20, count)
    struct.pack_into("<I", header, 0x28, first_offset)

    body = bytearray()
    for gx, gy, gw, gh, bx, by, adv in placements:
        body.extend(struct.pack("<HHHHhhH", gx, gy, gw, gh, bx, by, adv))

    out_mfnt.write_bytes(bytes(header) + bytes(body))
    print(
        f"[font] Wrote {out_png.name} ({atlas_w}x{atlas_h}, {out_png.stat().st_size} B) "
        f"and {out_mfnt.name} ({count} records, {out_mfnt.stat().st_size} B)"
    )


def make_rounded_9slice(
    out_path: Path,
    size: int,
    radius: int,
    border_px: int = 0,
    ss: int = 4,
    corners: tuple[bool, bool, bool, bool] = (True, True, True, True),
) -> None:
    """Create a 4x supersampled white RGBA 9-slice rounded rectangle (filled or stroke-only)."""
    hi_size = size * ss
    hi_r = radius * ss
    # Compute smooth SDF alpha mask at 4x supersampling
    alpha = Image.new("L", (hi_size, hi_size), 0)
    draw = ImageDraw.Draw(alpha)
    if border_px <= 0:
        draw.rounded_rectangle([0, 0, hi_size - 1, hi_size - 1], radius=hi_r, fill=255, corners=corners)
    else:
        draw.rounded_rectangle(
            [0, 0, hi_size - 1, hi_size - 1],
            radius=hi_r,
            fill=0,
            outline=255,
            width=border_px * ss,
            corners=corners,
        )
    alpha = alpha.resize((size, size), Image.Resampling.LANCZOS)
    white = Image.new("L", (size, size), 255)
    rgba = Image.merge("RGBA", (white, white, white, alpha))
    out_path.parent.mkdir(parents=True, exist_ok=True)
    rgba.save(out_path, optimize=True)
    print(f"[9slice] Wrote {out_path.name} ({size}x{size}, r={radius}, border={border_px}, {out_path.stat().st_size} B)")


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    build_mfnt_atlas(
        FONT_TTF,
        OUT_DIR / "nunito_bold.mfnt",
        OUT_DIR / "nunito_bold.png",
        target_cap_px=40,
        weight=750,
    )
    # 9-slice rounded cards (radius 18 -> slice [18, 18, 18, 18])
    make_rounded_9slice(OUT_DIR / "card_fill.png", size=48, radius=18, border_px=0)
    make_rounded_9slice(OUT_DIR / "card_border.png", size=48, radius=18, border_px=2)
    # 9-slice nested subcards / weapon cards (radius 14 -> slice [14, 14, 14, 14])
    make_rounded_9slice(OUT_DIR / "subcard_fill.png", size=40, radius=14, border_px=0)
    make_rounded_9slice(OUT_DIR / "subcard_border.png", size=40, radius=14, border_px=2)
    # 9-slice inner pills & tags (radius 10 -> slice [10, 10, 10, 10])
    make_rounded_9slice(OUT_DIR / "pill_fill.png", size=28, radius=10, border_px=0)
    make_rounded_9slice(OUT_DIR / "pill_border.png", size=28, radius=10, border_px=2)
    # 9-slice top-rounded folder tabs (radius 14 top-left/top-right, square bottom)
    make_rounded_9slice(OUT_DIR / "tab_fill.png", size=40, radius=14, border_px=0, corners=(True, True, False, False))
    make_rounded_9slice(OUT_DIR / "tab_border.png", size=40, radius=14, border_px=2, corners=(True, True, False, False))
    # 9-slice rounded progress bars (radius 9 -> slice [9, 9, 9, 9] / [9, 0, 9, 0])
    make_rounded_9slice(OUT_DIR / "bar_track.png", size=28, radius=9, border_px=0)
    make_rounded_9slice(OUT_DIR / "bar_fill.png", size=24, radius=9, border_px=0)

    # Clean-room crisp settings gear icon (48x48, 8 teeth)
    import math
    gs, gss = 48, 4
    gh = gs * gss
    gimg = Image.new("L", (gh, gh), 0)
    gd = ImageDraw.Draw(gimg)
    cx = cy = gh / 2.0
    for k in range(8):
        ang = k * math.pi / 4.0
        tx = cx + math.cos(ang) * (gh * 0.36)
        ty = cy + math.sin(ang) * (gh * 0.36)
        r_t = gh * 0.11
        gd.ellipse([tx - r_t, ty - r_t, tx + r_t, ty + r_t], fill=255)
    r_outer = gh * 0.34
    r_inner = gh * 0.15
    gd.ellipse([cx - r_outer, cy - r_outer, cx + r_outer, cy + r_outer], fill=255)
    gd.ellipse([cx - r_inner, cy - r_inner, cx + r_inner, cy + r_inner], fill=0)
    g_alpha = gimg.resize((gs, gs), Image.Resampling.LANCZOS)
    g_white = Image.new("L", (gs, gs), 255)
    Image.merge("RGBA", (g_white, g_white, g_white, g_alpha)).save(OUT_DIR / "settings_gear.png", optimize=True)

    total_bytes = sum(f.stat().st_size for f in OUT_DIR.iterdir() if f.is_file())
    print(f"[total] All clean-room UI assets in {OUT_DIR}: {total_bytes / 1024:.1f} KiB")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
