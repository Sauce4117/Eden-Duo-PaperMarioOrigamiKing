#!/usr/bin/env python3
"""Generate the refined 4-tab v0.1.2 package/dualscreen/manifest.json for OrigamiKing.

Pages (4 tabs matching the 4 bottom navigation buttons):
  0. field     — Area header, HP, Confetti, Coins, and Partner placeholder (v1.0)
  1. gear      — Hammers (4), Boots (4), and Equipped Accessories (6)
  2. map       — Context-aware Region | World map (flag `map_view`: 0=current W1..W6,
                 1..6=pinned W1..W6 via World node tap, 7=World overview)
  3. progress  — Compact 4-column Global Progress strip + browsable Streamer Area
                 Completion (flag `prog_view`: 0=current Streamer, 1..6=Red..Final)
"""

from __future__ import annotations

import json
import struct
from pathlib import Path
from typing import Any

REPO_ROOT = Path(__file__).resolve().parent.parent
PACKAGE_JSON_PATH = REPO_ROOT / "package" / "package.json"
MANIFEST_PATH = REPO_ROOT / "package" / "dualscreen" / "manifest.json"


def read_package_version() -> str:
    data = json.loads(PACKAGE_JSON_PATH.read_text(encoding="utf-8"))
    return str(data.get("version", "0.2.0"))


# ---------------------------------------------------------------------------
# Vanilla Lookup Tables (verified against TOK 1.0.1 RAM + tok-save-editor)
# ---------------------------------------------------------------------------

def pack_u16(code: str) -> str:
    return str(struct.unpack("<H", code.encode("ascii"))[0])


def pack_u32(code: str) -> str:
    return str(struct.unpack("<I", code.encode("ascii"))[0])


WORLD_NAMES: dict[str, str] = {
    pack_u16("W0"): "Prologue",
    pack_u16("W1"): "Red Streamer",
    pack_u16("W2"): "Blue Streamer",
    pack_u16("W3"): "Yellow Streamer",
    pack_u16("W4"): "Purple Streamer",
    pack_u16("W5"): "Green Streamer",
    pack_u16("W6"): "Final Area",
    pack_u16("W7"): "Toad Town",
}

AREA_NAMES: dict[str, str] = {
    # Prologue (W0)
    pack_u32("W0C1"): "Peach's Castle",
    pack_u32("W0C2"): "Peach's Castle",
    pack_u32("W0G1"): "Prologue",
    # Red Streamer (W1)
    pack_u32("W1G1"): "Toad Town",
    pack_u32("W1G2"): "Picnic Road",
    pack_u32("W1G3"): "Overlook Mountain",
    pack_u32("W1C1"): "Whispering Woods",
    pack_u32("W1C2"): "Graffiti Underground",
    pack_u32("W1C3"): "Earth Vellumental Temple",
    pack_u32("W1C4"): "Overlook Tower",
    # Blue Streamer (W2)
    pack_u32("W2G1"): "Autumn Mountain",
    pack_u32("W2G2"): "Shogun Studios",
    pack_u32("W2C1"): "Chestnut Valley",
    pack_u32("W2C2"): "Water Vellumental Shrine",
    pack_u32("W2C3"): "Eddy River",
    pack_u32("W2C4"): "Ninja Attraction",
    pack_u32("W2C5"): "Big Sho' Theater",
    # Yellow Streamer (W3)
    pack_u32("W3G1"): "Sweetpaper Valley",
    pack_u32("W3G2"): "Scorching Sandpaper Desert",
    pack_u32("W3G3"): "Shroom City",
    pack_u32("W3C1"): "Breezy Tunnel",
    pack_u32("W3C2"): "Scorching Sandpaper Minor",
    pack_u32("W3C3"): "Fire Vellumental Cave",
    pack_u32("W3C4"): "Temple of Shrooms",
    # Purple Streamer (W4)
    pack_u32("W4G1"): "The Great Sea",
    pack_u32("W4C1"): "The Princess Peach",
    pack_u32("W4C2"): "Ice Vellumental Mountain",
    pack_u32("W4C3"): "Sea Tower",
    # Green Streamer (W5)
    pack_u32("W5G1"): "Shangri-Spa",
    pack_u32("W5C1"): "Spring of Rainbows",
    pack_u32("W5C2"): "Spring of Jungle Mist",
    pack_u32("W5C3"): "Bowser's Castle",
    # Final Area (W6)
    pack_u32("W6C1"): "Hotfoot Crater",
    pack_u32("W6C2"): "Origami Castle",
    # Hub / Extras (W7)
    pack_u32("W7C1"): "Battle Lab",
    pack_u32("W7C2"): "Cafe",
}

WEAPON_NAMES: dict[str, str] = {
    "27": "Boots",
    "28": "Hammer",
    "29": "Shiny Boots",
    "30": "Flashy Boots",
    "31": "Legendary Boots",
    "32": "Gold Boots",
    "33": "Iron Boots",
    "34": "Shiny Iron Boots",
    "35": "Flashy Iron Boots",
    "36": "Legendary Iron Boots",
    "37": "Shiny Hammer",
    "38": "Flashy Hammer",
    "39": "Legendary Hammer",
    "40": "Gold Hammer",
    "41": "Hurlhammer",
    "42": "Flashy Hurlhammer",
    "43": "Fire Hammer",
    "44": "Ice Hammer",
}

ACCESSORY_NAMES: dict[str, str] = {
    "61": "Time Plus",
    "62": "Silver Time Plus",
    "63": "Gold Time Plus",
    "64": "Guard Plus",
    "65": "Silver Guard Plus",
    "66": "Gold Guard Plus",
    "67": "Heart Plus",
    "68": "Silver Heart Plus",
    "69": "Gold Heart Plus",
    "70": "Confetti Vacuum",
    "71": "Petal Bag",
    "72": "Coin Step Counter",
    "73": "Hidden Block Alert",
    "74": "Toad Alert",
    "75": "Treasure Alert",
    "76": "Ally Tambourine",
    "77": "Retro Soundbox",
    "78": "Bronze Membership Card",
    "79": "Silver Membership Card",
    "80": "Gold Membership Card",
}

# Great Sea 7x7 Chart: (col 0..6 A..G, row 0..6 1..7) -> (label, fill, border, text_color)
# F3 intentionally named "Crescent Moon Island" to avoid spoilers.
GREAT_SEA_ISLANDS: dict[tuple[int, int], tuple[str, str, str, str]] = {
    (1, 0): ("Sea Tower", "#FF2D233D", "#FF9A72D9", "#FFE5D1FF"),             # B1
    (3, 0): ("Spade\nIsland", "#FF203747", "#FF4E9AC0", "#FFD8F2FF"),         # D1
    (1, 2): ("Club\nIsland", "#FF1E3932", "#FF4BB390", "#FFD2F7E8"),          # B3
    (3, 2): ("Diamond\nIsland", "#FF1C3F4D", "#FF5FD0F5", "#FFE2F8FF"),       # D3
    (5, 2): ("Crescent\nMoon Island", "#FF38301D", "#FFD6AC4A", "#FFFFECC2"), # F3
    (0, 3): ("Hammer\nIsland", "#FF3B281E", "#FFD98A4E", "#FFFFE2C9"),        # A4
    (3, 3): ("Heart\nIsland", "#FF3D2228", "#FFE06572", "#FFFFD6DB"),         # D4
    (4, 3): ("Mushroom\nIsland", "#FF382420", "#FFD46A5B", "#FFFFDBD6"),      # E4
    (1, 4): ("? Island", "#FF38301D", "#FFD6AC4A", "#FFFFECC2"),              # B5
    (6, 4): ("Bonehead\nIsland", "#FF2C292A", "#FF9B928A", "#FFEAE2DA"),      # G5
    (2, 6): ("Scuffle\nIsland", "#FF3A2422", "#FFD96A5C", "#FFFFDDD9"),       # C7
}

# Area lists per Streamer for the browsable Progress tab:
# (display_name, zone_bind_name_or_None)
STREAMER_AREAS: dict[int, list[tuple[str, str | None]]] = {
    1: [
        ("Whispering Woods", "zone.w1c1"),
        ("Toad Town", "zone.w1g1"),
        ("Graffiti Underground", "zone.w1c2"),
        ("Picnic Road", "zone.w1g2"),
        ("Overlook Mountain", "zone.w1g3"),
        ("Earth Vellumental Temple", "zone.w1c3"),
        ("Overlook Tower", "zone.w1c4"),
    ],
    2: [
        ("Autumn Mountain", "zone.w2g1"),
        ("Chestnut Valley", "zone.w2c1"),
        ("Water Vellumental Shrine", "zone.w2c2"),
        ("Eddy River", "zone.w2c3"),
        ("Shogun Studios", "zone.w2g2"),
        ("Ninja Attraction", "zone.w2c4"),
        ("Big Sho' Theater", "zone.w2c5"),
    ],
    3: [
        ("Sweetpaper Valley", "zone.w3g1"),
        ("Breezy Tunnel", "zone.w3c1"),
        ("Shroom City", "zone.w3g3"),
        ("Scorching Sandpaper Desert", "zone.w3g2"),
        ("Sandpaper Minor", "zone.w3c2"),
        ("Sandpaper West", None),
        ("Sandpaper East", None),
        ("Sandpaper Far West", None),
        ("Sandpaper Far East", None),
        ("Fire Vellumental Cave", "zone.w3c3"),
        ("Temple of Shrooms", "zone.w3c4"),
    ],
    4: [
        ("The Great Sea", "zone.w4g1"),
        ("The Princess Peach", "zone.w4c1"),
        ("Ice Vellumental Mountain", "zone.w4c2"),
        ("Diamond Island", None),
        ("Sea Tower", "zone.w4c3"),
    ],
    5: [
        ("Shangri-Spa", "zone.w5g1"),
        ("Spring of Jungle Mist", "zone.w5c2"),
        ("Spring of Rainbows", "zone.w5c1"),
        ("Bowser's Castle", "zone.w5c3"),
    ],
    6: [
        ("Hotfoot Crater", "zone.w6c1"),
        ("Origami Castle", "zone.w6c2"),
    ],
}


# ---------------------------------------------------------------------------
# Palette — warm-dark origami cardstock with low-contrast structural borders
# ---------------------------------------------------------------------------
BG_CANVAS = "#FF171311"
CARD_FILL = "#FF231E1B"
CARD_BORDER = "#FF362F2A"
SUBCARD_FILL = "#FF2B2521"
SUBCARD_BORDER = "#FF3E3630"
INSET_FILL = "#FF1C1816"
INSET_BORDER = "#FF2E2823"
EMPTY_FILL = "#FF1B1715"
EMPTY_BORDER = "#FF2A2420"
TRACK_FILL = "#FF151210"

TEXT_PRIMARY = "#FFFFF7EB"
TEXT_BODY = "#FFD6CBC0"
TEXT_MUTED = "#FF968A7E"
TEXT_DIM = "#FF73685E"
TEXT_EMPTY = "#FF5D534A"

HP_BAR = "#FFE84A52"
HP_TEXT = "#FFFF8E93"
HP_PILL_BG = "#FF3C2022"

CONFETTI_BAR = "#FF41C4EC"
CONFETTI_TEXT = "#FF86E0FA"
CONFETTI_PILL_BG = "#FF1B333E"

COINS_GOLD = "#FFF4C547"
TOADS_MINT = "#FF5CDCA2"
ACC_LAVENDER = "#FFD2A4FF"
ACC_CARD_FILL = "#FF2A2133"
ACC_CARD_BORDER = "#FF543F6E"
ACC_NAME_TEXT = "#FFEBDCFF"

HAMMER_TITLE = "#FFF2A95E"
BOOTS_TITLE = "#FF74D4F5"
PARTNER_TITLE = "#FFF5B864"
MAP_BLUE = "#FF65C8F5"

DUR_GREEN_BAR = "#FF45CE90"
DUR_GREEN_BG = "#FF1E382C"
DUR_GREEN_TXT = "#FF74ECB3"

DUR_AMBER_BAR = "#FFF0B342"
DUR_AMBER_BG = "#FF3C2F18"
DUR_AMBER_TXT = "#FFF8CD6E"

DUR_RED_BAR = "#FFE64B50"
DUR_RED_BG = "#FF3E1E20"
DUR_RED_TXT = "#FFFF8286"


def card_9slice(
    rect: list[int],
    fill: str = CARD_FILL,
    border: str = CARD_BORDER,
    kind: str = "card",
    extra: dict[str, Any] | None = None,
) -> list[dict[str, Any]]:
    """Emit a 9-sliced rounded fill + optional low-contrast border pair."""
    if kind == "card":
        r = 18
        f_src, b_src = "file:ui/card_fill.png", "file:ui/card_border.png"
    elif kind == "subcard":
        r = 14
        f_src, b_src = "file:ui/subcard_fill.png", "file:ui/subcard_border.png"
    elif kind == "tab":
        r = 14
        f_src, b_src = "file:ui/tab_fill.png", "file:ui/tab_border.png"
    else:
        r = 10
        f_src, b_src = "file:ui/pill_fill.png", "file:ui/pill_border.png"

    ex = dict(extra or {})
    out = [
        {
            "type": "image",
            "rect": list(rect),
            "src": f_src,
            "fill": "slice",
            "slice": [r, r, r, r],
            "tint": fill,
            **ex,
        }
    ]
    if border:
        out.append(
            {
                "type": "image",
                "rect": list(rect),
                "src": b_src,
                "fill": "slice",
                "slice": [r, r, r, r],
                "tint": border,
                **ex,
            }
        )
    return out


def rounded_button(
    wid: str,
    rect: list[int],
    text: str,
    on_tap: str,
    text_scale: int,
    text_color: str,
    fill: str = "",
    border: str = "",
    kind: str = "pill",
    extra: dict[str, Any] | None = None,
) -> list[dict[str, Any]]:
    """Emit a 9-sliced small-radius rounded-rectangle button + transparent tap target."""
    if kind == "card":
        r = 18
        f_src, b_src = "file:ui/card_fill.png", "file:ui/card_border.png"
    elif kind == "subcard":
        r = 14
        f_src, b_src = "file:ui/subcard_fill.png", "file:ui/subcard_border.png"
    elif kind == "tab":
        r = 14
        f_src, b_src = "file:ui/tab_fill.png", "file:ui/tab_border.png"
    else:
        r = 10
        f_src, b_src = "file:ui/pill_fill.png", "file:ui/pill_border.png"

    ex = dict(extra or {})
    out: list[dict[str, Any]] = []
    if fill:
        out.append({
            "type": "image",
            "rect": list(rect),
            "src": f_src,
            "fill": "slice",
            "slice": [r, r, r, r],
            "tint": fill,
            **ex,
        })
    if border:
        out.append({
            "type": "image",
            "rect": list(rect),
            "src": b_src,
            "fill": "slice",
            "slice": [r, r, r, r],
            "tint": border,
            **ex,
        })
    out.append({
        "type": "button",
        "id": wid,
        "rect": list(rect),
        "text": text,
        "align": "center",
        "text_scale": text_scale,
        "border": 0,
        "bg": "#00000000",
        "color": text_color,
        "on_tap": on_tap,
        **ex,
    })
    return out


def rounded_bar(
    rect: list[int],
    bind: str,
    tint: str,
    max_bind: str | None = None,
    max_const: int | None = None,
    track_tint: str = TRACK_FILL,
    extra: dict[str, Any] | None = None,
) -> list[dict[str, Any]]:
    """Emit a recessed 9-slice rounded track + 9-slice rounded filled bar."""
    ex = dict(extra or {})
    bar_w: dict[str, Any] = {
        "type": "bar",
        "rect": list(rect),
        "bind": bind,
        "image": "file:ui/bar_fill.png",
        "fill": "slice",
        "slice": [9, 0, 9, 0],
        "tint": tint,
        "color": tint,
        "bg": "#00000000",
        "frame": 0,
        **ex,
    }
    if max_bind is not None:
        bar_w["max_bind"] = max_bind
    if max_const is not None:
        bar_w["max"] = max_const

    return [
        {
            "type": "image",
            "rect": list(rect),
            "src": "file:ui/bar_track.png",
            "fill": "slice",
            "slice": [9, 9, 9, 9],
            "tint": track_tint,
            **ex,
        },
        bar_w,
    ]


# ---------------------------------------------------------------------------
# Shared Persistent Chrome (Header + 4-Tab Bottom Navigation Bar)
# ---------------------------------------------------------------------------

def build_area_header() -> list[dict[str, Any]]:
    """Compact single-row global header: colored Region | Area Title on left, Settings gear on right."""
    w: list[dict[str, Any]] = []
    w.extend(card_9slice([32, 18, 1176, 76], CARD_FILL, CARD_BORDER, "card"))

    hdr_worlds = [
        ("W0", "Prologue", "#FFD9A74A"),
        ("W1", "Red Streamer", "#FFE55A62"),
        ("W2", "Blue Streamer", "#FF48B8F0"),
        ("W3", "Yellow Streamer", "#FFF5C242"),
        ("W4", "Purple Streamer", "#FFB985F7"),
        ("W5", "Green Streamer", "#FF4AD98A"),
        ("W6", "Final Area", "#FFF5C242"),
    ]
    for wcode, wlabel, wcol in hdr_worlds:
        w.append({
            "type": "label",
            "rect": [58, 38, 0, 0],
            "text": wlabel,
            "text_scale": 5,
            "color": wcol,
            "need_bind": f"hdr_{wcode.lower()}",
        })
    w.append({
        "type": "label",
        "rect": [58, 38, 0, 0],
        "bind_text": "area.world",
        "text_scale": 5,
        "color": COINS_GOLD,
        "hide_bind": "area.world_known",
        "hide_eq": 1,
    })

    w.append({
        "type": "label",
        "rect": [12, 38, 0, 0],
        "x_bind": "mod.hdr.sep_x",
        "x_scale": 1000,
        "text_bind": "area.map_id4",
        "text_map": AREA_NAMES,
        "text_scale": 5,
        "fit_text": True,
        "text_min_scale": 4,
        "wrap_width": 730,
        "max_lines": 1,
        "color": TEXT_PRIMARY,
        "need_bind": "area.name_known",
    })
    w.append({
        "type": "value",
        "rect": [12, 40, 0, 0],
        "x_bind": "mod.hdr.sep_x",
        "x_scale": 1000,
        "bind": "map_ch{i}",
        "table": "ascii",
        "align": "center",
        "text_scale": 4,
        "color": TEXT_PRIMARY,
        "repeat": 24,
        "repeat_dx": 17,
        "hide_bind": "area.name_known",
        "hide_eq": 1,
    })

    w.append({
        "type": "button",
        "id": "hdr_settings",
        "rect": [1134, 28, 56, 56],
        "on_tap": "open_settings",
        "text": "",
        "frame": 0,
        "bg": "#00000000",
        "color": "#00000000",
    })
    w.append({
        "type": "image",
        "rect": [1142, 36, 40, 40],
        "src": "file:ui/settings_gear.png",
        "tint": TEXT_MUTED,
    })
    return w


def build_cheats_scroll_region() -> dict[str, Any]:
    return {
        "id": "cheats_scroll",
        "rect": [164, 192, 912, 700],
        "count_bind": "mod.ready",
        "row_h": 1712,
        "cols": 1,
        "pad": 0,
        "show_bind": "settings_tab_1",
        "fling": True,
        "friction": 0.135,
        "bar": "#FF9B8E82",
        "bar_track": "#2EFFFFFF",
        "bar_w": 8,
    }


def build_settings_overlay() -> list[dict[str, Any]]:
    """Modal Companion Settings & Cheats overlay gated by @flag:settings_open."""
    gate = "@flag:settings_open"
    tab_settings = "settings_tab_0"
    tab_cheats = "settings_tab_1"

    o: list[dict[str, Any]] = [
        {
            "type": "rect",
            "rect": [0, 0, 1240, 1080],
            "bg": "#D80D0B0A",
            "color": "#00000000",
            "frame": 0,
            "need_bind": gate,
        },
        {
            "type": "rect",
            "rect": [0, 0, 1240, 1080],
            "bg": "#00000000",
            "color": "#00000000",
            "frame": 0,
            "input_block": True,
            "need_bind": tab_settings,
        },
        # On Cheats tab, block touches outside cheats_scroll [164, 192, 912, 700] without
        # placing input_block over the scroll viewport itself (which can block scroll drags).
        {"type": "rect", "rect": [0, 0, 1240, 192], "bg": "#00000000", "color": "#00000000", "frame": 0, "input_block": True, "need_bind": tab_cheats},
        {"type": "rect", "rect": [0, 892, 1240, 188], "bg": "#00000000", "color": "#00000000", "frame": 0, "input_block": True, "need_bind": tab_cheats},
        {"type": "rect", "rect": [0, 192, 164, 700], "bg": "#00000000", "color": "#00000000", "frame": 0, "input_block": True, "need_bind": tab_cheats},
        {"type": "rect", "rect": [1076, 192, 164, 700], "bg": "#00000000", "color": "#00000000", "frame": 0, "input_block": True, "need_bind": tab_cheats},
    ]
    o.append({"type": "rect", "rect": [140, 90, 960, 900], "bg": CARD_FILL, "color": "#00000000", "frame": 0, "need_bind": gate})
    o.extend(card_9slice([140, 90, 960, 900], CARD_FILL, "", "card", {"need_bind": gate}))

    # ---- Cheats Tab (Scrollable Middle Viewport — repeat=1 enables native scroll offset & scissor clip) ----
    def sc_extra(y: int, h: int, extra_cond: str = "") -> dict[str, Any]:
        return {"scroll": "cheats_scroll", "repeat": 1, "need_bind": extra_cond or tab_cheats}

    def add_section_header(y: int, title: str, bind_text: str | None = None) -> None:
        lbl: dict[str, Any] = {
            "type": "label",
            "rect": [176, y, 0, 0],
            "text": title,
            "text_scale": 4,
            "color": COINS_GOLD,
            **sc_extra(y, 34),
        }
        if bind_text:
            lbl["bind_text"] = bind_text
        o.append(lbl)

    def add_bool_cheat_row(y: int, title: str, desc: str, action: str, key: str) -> None:
        rh = 132
        o.extend(card_9slice([176, y, 872, rh], SUBCARD_FILL, "", "subcard", sc_extra(y, rh)))
        o.append({
            "type": "button",
            "id": f"cheat_row_{key}",
            "rect": [176, y, 872, rh],
            "on_tap": action,
            "text": "",
            "frame": 0,
            "bg": "#00000000",
            "color": "#00000000",
            **sc_extra(y, rh),
        })
        o.append({
            "type": "label",
            "rect": [200, y + 16, 0, 0],
            "text": title,
            "text_scale": 5,
            "color": TEXT_PRIMARY,
            **sc_extra(y, rh),
        })
        o.append({
            "type": "label",
            "rect": [200, y + 54, 0, 0],
            "text": desc,
            "text_scale": 4,
            "wrap_width": 660,
            "max_lines": 2,
            "line_gap": 10,
            "color": TEXT_MUTED,
            **sc_extra(y, rh),
        })
        on_g = f"cheat_{key}_on"
        off_g = f"cheat_{key}_off"
        py = y + 42
        o.extend(card_9slice([892, py, 66, 48], SUBCARD_FILL, SUBCARD_BORDER, "pill", sc_extra(y, rh, off_g)))
        o.append({"type": "label", "rect": [925, py + 11, 0, 0], "align": "center", "text": "Off", "text_scale": 4, "color": TEXT_PRIMARY, **sc_extra(y, rh, off_g)})
        o.extend(card_9slice([892, py, 66, 48], EMPTY_FILL, EMPTY_BORDER, "pill", sc_extra(y, rh, on_g)))
        o.append({"type": "label", "rect": [925, py + 11, 0, 0], "align": "center", "text": "Off", "text_scale": 4, "color": TEXT_MUTED, **sc_extra(y, rh, on_g)})
        o.extend(card_9slice([964, py, 66, 48], DUR_GREEN_BG, "", "pill", sc_extra(y, rh, on_g)))
        o.append({"type": "label", "rect": [997, py + 11, 0, 0], "align": "center", "text": "On", "text_scale": 4, "color": DUR_GREEN_TXT, **sc_extra(y, rh, on_g)})
        o.extend(card_9slice([964, py, 66, 48], EMPTY_FILL, EMPTY_BORDER, "pill", sc_extra(y, rh, off_g)))
        o.append({"type": "label", "rect": [997, py + 11, 0, 0], "align": "center", "text": "On", "text_scale": 4, "color": TEXT_MUTED, **sc_extra(y, rh, off_g)})

    # Section 1: MOVEMENT / EXPLORATION
    add_section_header(202, "MOVEMENT / EXPLORATION")

    # 1. Movement Speed [Off | 1.5x | 2x | 4x]
    sy = 242
    o.extend(card_9slice([176, sy, 872, 132], SUBCARD_FILL, "", "subcard", sc_extra(sy, 132)))
    o.append({"type": "label", "rect": [200, sy + 16, 0, 0], "text": "Movement Speed", "text_scale": 5, "color": TEXT_PRIMARY, **sc_extra(sy, 132)})
    o.append({"type": "label", "rect": [200, sy + 54, 0, 0], "text": "Boosts overworld run speed", "text_scale": 4, "color": TEXT_MUTED, **sc_extra(sy, 132)})
    o.append({"type": "label", "rect": [200, sy + 86, 0, 0], "text": "(1.5x = Rabbit Espresso)", "text_scale": 4, "color": TEXT_MUTED, **sc_extra(sy, 132)})
    speed_opts = [(0, "Off", "cheat_speed_0"), (1, "1.5x", "cheat_speed_1"), (2, "2x", "cheat_speed_2"), (3, "4x", "cheat_speed_3")]
    for idx, lbl, act in speed_opts:
        bx = 738 + idx * 74
        g_on = f"cheat_speed_{idx}_on"
        g_off = f"cheat_speed_{idx}_off"
        o.extend(rounded_button(f"btn_spd_{idx}_on", [bx, sy + 42, 68, 48], lbl, act, 4, DUR_GREEN_TXT, DUR_GREEN_BG, "", "pill", sc_extra(sy, 132, g_on)))
        o.extend(rounded_button(f"btn_spd_{idx}_off", [bx, sy + 42, 68, 48], lbl, act, 4, TEXT_MUTED, EMPTY_FILL, EMPTY_BORDER, "pill", sc_extra(sy, 132, g_off)))

    add_bool_cheat_row(386, "Star Power", "Grants the invincibility of the Star power-up", "cheat_toggle_star", "star")
    add_bool_cheat_row(530, "Infinite Health", "Keeps current HP topped up to your max HP cap", "cheat_toggle_inf_hp", "inf_hp")
    add_bool_cheat_row(674, "Infinite Confetti", "Keeps your confetti bag full up to your current bag cap", "cheat_toggle_inf_confetti", "inf_confetti")

    # Section 2: MAX HEALTH POINTS (CURRENT {cur_max_hp})
    add_section_header(826, "MAX HEALTH POINTS (CURRENT --)", bind_text="mod.cheat.hp_header")
    o.extend(card_9slice([176, 866, 872, 116], DUR_AMBER_BG, "", "subcard", sc_extra(866, 116)))
    o.append({
        "type": "label",
        "rect": [200, 880, 0, 0],
        "text": "WARNING: Max HP changes are saved with any manual or auto-save. Your original Max HP at session start is cached, but lost after closing.",
        "text_scale": 4,
        "wrap_width": 824,
        "max_lines": 3,
        "line_gap": 10,
        "color": DUR_AMBER_TXT,
        **sc_extra(866, 116),
    })

    # Fine Tune Max HP [-5] [+5]
    o.extend(card_9slice([176, 994, 872, 84], SUBCARD_FILL, "", "subcard", sc_extra(994, 84)))
    o.append({"type": "label", "rect": [200, 1018, 0, 0], "text": "Fine Tune Max HP", "text_scale": 5, "color": TEXT_PRIMARY, **sc_extra(994, 84)})
    o.extend(rounded_button("btn_hp_m5", [844, 1012, 88, 48], "-5", "cheat_hp_minus5", 4, TEXT_PRIMARY, EMPTY_FILL, SUBCARD_BORDER, "pill", sc_extra(994, 84)))
    o.extend(rounded_button("btn_hp_p5", [942, 1012, 88, 48], "+5", "cheat_hp_plus5", 4, TEXT_PRIMARY, EMPTY_FILL, SUBCARD_BORDER, "pill", sc_extra(994, 84)))

    # Quick Select Max HP [50] [150] [300] [500]
    o.extend(card_9slice([176, 1090, 872, 84], SUBCARD_FILL, "", "subcard", sc_extra(1090, 84)))
    o.append({"type": "label", "rect": [200, 1114, 0, 0], "text": "Quick Select Max HP", "text_scale": 5, "color": TEXT_PRIMARY, **sc_extra(1090, 84)})
    for idx, hp_val in enumerate((50, 150, 300, 500)):
        bx = 682 + idx * 90
        g_on = f"cheat_hp_eq_{hp_val}_on"
        g_off = f"cheat_hp_eq_{hp_val}_off"
        o.extend(rounded_button(f"btn_hp_{hp_val}_on", [bx, 1108, 80, 48], str(hp_val), f"cheat_hp_{hp_val}", 4, DUR_GREEN_TXT, DUR_GREEN_BG, "", "pill", sc_extra(1090, 84, g_on)))
        o.extend(rounded_button(f"btn_hp_{hp_val}_off", [bx, 1108, 80, 48], str(hp_val), f"cheat_hp_{hp_val}", 4, TEXT_PRIMARY, EMPTY_FILL, SUBCARD_BORDER, "pill", sc_extra(1090, 84, g_off)))

    # Restore Max HP to Session Start [Restore to {X}]
    o.extend(card_9slice([176, 1186, 872, 84], SUBCARD_FILL, "", "subcard", sc_extra(1186, 84)))
    o.append({"type": "label", "rect": [200, 1210, 0, 0], "text": "Restore Max HP to Session Start", "text_scale": 5, "color": TEXT_PRIMARY, **sc_extra(1186, 84)})
    o.extend(rounded_button(
        "btn_hp_restore_on", [794, 1204, 236, 48], "", "cheat_hp_restore", 4,
        DUR_GREEN_TXT, DUR_GREEN_BG, "", "pill", sc_extra(1186, 84, "cheat_hp_changed"),
    ))
    o.append({
        "type": "label",
        "rect": [912, 1215, 0, 0],
        "align": "center",
        "text": "Restore to --",
        "bind_text": "mod.cheat.restore_label",
        "text_scale": 4,
        "color": DUR_GREEN_TXT,
        **sc_extra(1186, 84, "cheat_hp_changed"),
    })
    o.extend(card_9slice([794, 1204, 236, 48], EMPTY_FILL, EMPTY_BORDER, "pill", sc_extra(1186, 84, "cheat_hp_unchanged")))
    o.append({
        "type": "label",
        "rect": [912, 1215, 0, 0],
        "align": "center",
        "text": "Restore to --",
        "bind_text": "mod.cheat.restore_label",
        "text_scale": 4,
        "color": TEXT_MUTED,
        **sc_extra(1186, 84, "cheat_hp_unchanged"),
    })

    # Section 3: BATTLE ADJUSTMENTS
    add_section_header(1290, "BATTLE ADJUSTMENTS")

    # Callout: Overworld Enemies Defeated On Hammer/Jump
    cy = 1330
    o.extend(card_9slice([176, cy, 872, 118], SUBCARD_FILL, "", "subcard", sc_extra(cy, 118)))
    o.append({"type": "label", "rect": [200, cy + 16, 0, 0], "text": "Overworld Enemies Defeated On Hammer/Jump", "text_scale": 5, "color": TEXT_PRIMARY, **sc_extra(cy, 118)})
    o.append({"type": "label", "rect": [200, cy + 56, 0, 0], "text": "Automatically active when HP>=300", "text_scale": 4, "wrap_width": 824, "max_lines": 2, "line_gap": 10, "color": TEXT_MUTED, **sc_extra(cy, 118)})

    add_bool_cheat_row(1460, "Weak Enemies", "Drops weak non-boss enemies to 1 HP at battle start", "cheat_toggle_weak", "weak")
    add_bool_cheat_row(1604, "Action Count = 5", "Sets available battle actions per turn to 5", "cheat_toggle_actions5", "actions5")
    add_bool_cheat_row(1748, "Infinite Weapon Durability", "Prevents equipped weapons from breaking", "cheat_toggle_durability", "durability")

    # ---- Pinned Top Bar: [ Settings ] [ Cheats ] ... [ X ] ----
    o.extend(rounded_button(
        wid="tab_settings_active",
        rect=[176, 114, 180, 52],
        text="Settings",
        on_tap="open_settings_tab",
        text_scale=4,
        text_color="#FF1E1916",
        fill=COINS_GOLD,
        border="",
        kind="pill",
        extra={"need_bind": tab_settings},
    ))
    o.extend(rounded_button(
        wid="tab_settings_inactive",
        rect=[176, 114, 180, 52],
        text="Settings",
        on_tap="open_settings_tab",
        text_scale=4,
        text_color=TEXT_MUTED,
        fill=SUBCARD_FILL,
        border=SUBCARD_BORDER,
        kind="pill",
        extra={"need_bind": tab_cheats},
    ))
    o.extend(rounded_button(
        wid="tab_cheats_active",
        rect=[368, 114, 180, 52],
        text="Cheats",
        on_tap="open_cheats_tab",
        text_scale=4,
        text_color="#FF1E1916",
        fill=COINS_GOLD,
        border="",
        kind="pill",
        extra={"need_bind": tab_cheats},
    ))
    o.extend(rounded_button(
        wid="tab_cheats_inactive",
        rect=[368, 114, 180, 52],
        text="Cheats",
        on_tap="open_cheats_tab",
        text_scale=4,
        text_color=TEXT_MUTED,
        fill=SUBCARD_FILL,
        border=SUBCARD_BORDER,
        kind="pill",
        extra={"need_bind": tab_settings},
    ))
    o.extend(rounded_button(
        wid="settings_close_x",
        rect=[1012, 114, 52, 52],
        text="X",
        on_tap="close_settings",
        text_scale=4,
        text_color="#FFFFF8EE",
        fill=SUBCARD_FILL,
        border=SUBCARD_BORDER,
        kind="pill",
        extra={"need_bind": gate},
    ))
    o.append({
        "type": "rect",
        "rect": [164, 178, 912, 2],
        "bg": CARD_BORDER,
        "color": "#00000000",
        "frame": 0,
        "need_bind": gate,
    })

    # ---- Settings Tab (preserved toggles) ----
    toggles = [
        ("Show unvisited areas in Progress", "toggle_unvisited", "show_unvisited"),
        ("Spoiler-safe Partner card", "toggle_spoiler", "spoiler_safe"),
        ("Show live weapon damage", "toggle_dmg", "show_dmg"),
        ("Standby during cutscenes", "toggle_cutscene", "standby_cutscenes"),
    ]
    for idx, (label, act, opt_key) in enumerate(toggles):
        ry = 216 + idx * 124
        o.extend(card_9slice([180, ry, 880, 104], SUBCARD_FILL, "", "subcard", {"need_bind": tab_settings}))
        o.append({
            "type": "button",
            "id": f"settings_row_{opt_key}",
            "rect": [180, ry, 880, 104],
            "on_tap": act,
            "text": "",
            "frame": 0,
            "bg": "#00000000",
            "color": "#00000000",
            "need_bind": tab_settings,
        })
        o.append({
            "type": "label",
            "rect": [208, ry + 36, 0, 0],
            "text": label,
            "text_scale": 4,
            "color": TEXT_BODY,
            "need_bind": tab_settings,
        })
        on_gate = f"settings_{opt_key}_on"
        off_gate = f"settings_{opt_key}_off"
        o.extend(card_9slice([932, ry + 28, 100, 48], DUR_GREEN_BG, "", "pill", {"need_bind": on_gate}))
        o.append({
            "type": "label",
            "rect": [982, ry + 39, 0, 0],
            "align": "center",
            "text": "ON",
            "text_scale": 4,
            "color": DUR_GREEN_TXT,
            "need_bind": on_gate,
        })
        o.extend(card_9slice([932, ry + 28, 100, 48], SUBCARD_FILL, SUBCARD_BORDER, "pill", {"need_bind": off_gate}))
        o.append({
            "type": "label",
            "rect": [982, ry + 39, 0, 0],
            "align": "center",
            "text": "OFF",
            "text_scale": 4,
            "color": TEXT_MUTED,
            "need_bind": off_gate,
        })

    # ---- Pinned Footer ----
    o.append({
        "type": "rect",
        "rect": [164, 902, 912, 2],
        "bg": CARD_BORDER,
        "color": "#00000000",
        "frame": 0,
        "need_bind": gate,
    })
    o.append({
        "type": "label",
        "rect": [176, 928, 0, 0],
        "text": "Active Cheats: 0",
        "bind_text": "mod.cheat.active_text",
        "text_scale": 4,
        "color": TEXT_BODY,
        "need_bind": tab_cheats,
    })
    o.extend(rounded_button(
        wid="cheats_reset_all",
        rect=[872, 916, 192, 52],
        text="Reset All",
        on_tap="cheat_reset_all",
        text_scale=4,
        text_color=HP_TEXT,
        fill=HP_PILL_BG,
        border="",
        kind="pill",
        extra={"need_bind": tab_cheats},
    ))
    return o


def build_standby_page() -> dict[str, Any]:
    """Full-screen companion boot splash shown on title screen, file select, and standby."""
    w: list[dict[str, Any]] = []
    # lg_UI_TitleLogo (bntx_offs[1] in ui/title/TitleLogo.bfres.zst) is 1024x384 native (8:3).
    # Center it 1:1 on the 1240x1080 canvas: x = (1240 - 1024) / 2 = 108.
    w.append({
        "type": "image",
        "id": "standby_title_logo",
        "rect": [108, 300, 1024, 384],
        "src": "module:tok:title/logo",
        "fit": "contain",
        "need_bind": "mod.ready",
    })
    w.append({
        "type": "label",
        "id": "standby_subtitle",
        "rect": [620, 720, 0, 0],
        "align": "center",
        "text": f"Dual Screen Companion v{read_package_version()}",
        "text_scale": 5,
        "color": TEXT_BODY,
        "need_bind": "mod.ready",
    })
    return {"id": "standby", "title": "Standby", "widgets": w}


def build_nav_bar(active_tab: str) -> list[dict[str, Any]]:
    """Bottom 4-tab folder navigation bar: Field | Gear | Map | Progress (top-rounded only)."""
    tabs = [
        ("field", "nav_field", "Field", "goto_field", "#FFC93B43"),
        ("gear", "nav_gear", "Gear", "goto_gear", "#FFD9822B"),
        ("map", "nav_map", "Map", "goto_map", "#FF2E86B8"),
        ("progress", "nav_progress", "Progress", "goto_progress", "#FF2D9E6E"),
    ]
    out: list[dict[str, Any]] = []
    for i, (tab_id, wid, label, action, accent_col) in enumerate(tabs):
        is_active = active_tab == tab_id
        x = 32 + i * 299
        if is_active:
            out.extend(rounded_button(
                wid=wid,
                rect=[x, 948, 279, 98],
                text=label,
                on_tap=action,
                text_scale=6,
                text_color="#FF1E1814",
                fill="#FFE5D0AF",
                border="#FFF4E5CC",
                kind="tab",
            ))
            out.extend(card_9slice([x + 24, 1034, 231, 6], accent_col, "", "pill"))
        else:
            out.extend(rounded_button(
                wid=wid,
                rect=[x, 964, 279, 82],
                text=label,
                on_tap=action,
                text_scale=5,
                text_color="#FF8F8378",
                fill="#FF201B18",
                border="#FF383029",
                kind="tab",
            ))
    return out


# ---------------------------------------------------------------------------
# Page 0: Field
# ---------------------------------------------------------------------------

def build_field_page() -> dict[str, Any]:
    w: list[dict[str, Any]] = []
    w.extend(build_area_header())

    # 2x2 Top Grid (Overworld only): HP & Confetti (y=112..388, h=276)
    w.extend(card_9slice([32, 112, 572, 276], CARD_FILL, CARD_BORDER, "card", {"need_bind": "field_overworld"}))
    w.append({"type": "label", "rect": [60, 146, 0, 0], "text": "HP", "text_scale": 6, "color": HP_TEXT, "need_bind": "field_overworld"})
    w.append({
        "type": "value",
        "rect": [576, 148, 0, 0],
        "align": "right",
        "bind": "hp",
        "max_bind": "hp_max",
        "max_sep": " / ",
        "text_scale": 7,
        "color": TEXT_PRIMARY,
        "need_bind": "field_overworld",
    })
    w.extend(rounded_bar([60, 260, 516, 42], bind="hp", max_bind="hp_max", tint=HP_BAR, extra={"need_bind": "field_overworld"}))

    w.extend(card_9slice([636, 112, 572, 276], CARD_FILL, CARD_BORDER, "card", {"need_bind": "field_overworld"}))
    w.append({"type": "label", "rect": [664, 146, 0, 0], "text": "Confetti", "text_scale": 6, "color": CONFETTI_TEXT, "need_bind": "field_overworld"})
    w.append({
        "type": "value",
        "rect": [1180, 148, 0, 0],
        "align": "right",
        "bind": "confetti",
        "max_bind": "confetti_max",
        "max_sep": " / ",
        "text_scale": 7,
        "color": TEXT_PRIMARY,
        "need_bind": "field_overworld",
    })
    w.extend(rounded_bar([664, 260, 516, 42], bind="confetti", max_bind="confetti_max", tint=CONFETTI_BAR, extra={"need_bind": "field_overworld"}))

    # Battle Zone 1: Full-Width Top Status Bar (Wave | Phase | Attack Bonus)
    w.extend(card_9slice([32, 112, 1176, 84], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": "mod.in_battle"}))
    w.append({"type": "label", "rect": [56, 136, 0, 0], "bind_text": "mod.btl.wave_text", "text_scale": 6, "color": TEXT_PRIMARY, "need_bind": "mod.in_battle"})
    w.append({"type": "label", "rect": [585, 136, 0, 0], "align": "center", "bind_text": "mod.btl.phase", "text_scale": 6, "color": CONFETTI_TEXT, "need_bind": "mod.in_battle"})
    w.extend(card_9slice([858, 126, 330, 56], "#FF4A3B18", COINS_GOLD, "pill", {"need_bind": "btl_lineup_on"}))
    w.append({"type": "label", "rect": [1023, 139, 0, 0], "align": "center", "bind_text": "mod.btl.lineup_bonus", "text_scale": 5, "color": COINS_GOLD, "need_bind": "btl_lineup_on"})
    w.extend(card_9slice([858, 126, 330, 56], INSET_FILL, "#FF4B5563", "pill", {"need_bind": "btl_lineup_off"}))
    w.append({"type": "label", "rect": [1023, 139, 0, 0], "align": "center", "bind_text": "mod.btl.lineup_bonus", "text_scale": 5, "color": "#FF94A3B8", "need_bind": "btl_lineup_off"})

    # Row 2 Left: Coins (hidden in battle)
    w.extend(card_9slice([32, 408, 572, 276], CARD_FILL, CARD_BORDER, "card", {"need_bind": "field_overworld"}))
    w.append({"type": "label", "rect": [60, 442, 0, 0], "text": "Coins", "text_scale": 6, "color": COINS_GOLD, "need_bind": "field_overworld"})
    w.append({"type": "value", "rect": [60, 526, 0, 0], "bind": "coins", "group": True, "text_scale": 12, "color": TEXT_PRIMARY, "need_bind": "field_overworld"})

    # Row 2 Right: Multi-Member Partner Card (hidden in battle)
    w.extend(card_9slice([636, 408, 572, 276], CARD_FILL, CARD_BORDER, "card", {"need_bind": "field_overworld"}))
    w.append({"type": "label", "rect": [664, 434, 0, 0], "text": "Partner", "text_scale": 6, "color": PARTNER_TITLE, "need_bind": "field_overworld"})

    w.append({
        "type": "label",
        "rect": [922, 546, 0, 0],
        "align": "center",
        "text": "Traveling Solo",
        "text_scale": 5,
        "color": TEXT_MUTED,
        "need_bind": "field_party_0",
    })

    # 1 companion: centered portrait
    w.append({
        "type": "image",
        "rect": [842, 466, 160, 160],
        "src_bind": "mod.party.0.icon",
        "need_bind": "field_party_1",
    })
    w.append({
        "type": "label",
        "rect": [922, 636, 0, 0],
        "align": "center",
        "bind_text": "mod.party.0.name",
        "text_scale": 5,
        "fit_text": True,
        "text_min_scale": 4,
        "wrap_width": 460,
        "max_lines": 1,
        "color": TEXT_PRIMARY,
        "need_bind": "field_party_1",
    })

    # 2 companions: 2 equal columns (24px clear below "Partner" title)
    for idx, cx in enumerate((793, 1051)):
        w.append({
            "type": "image",
            "rect": [cx - 60, 484, 120, 120],
            "src_bind": f"mod.party.{idx}.icon",
            "need_bind": "field_party_2",
        })
        w.append({
            "type": "label",
            "rect": [cx, 616, 0, 0],
            "align": "center",
            "bind_text": f"mod.party.{idx}.name",
            "text_scale": 4,
            "fit_text": True,
            "text_min_scale": 3,
            "wrap_width": 230,
            "max_lines": 2,
            "line_gap": 4,
            "color": TEXT_PRIMARY,
            "need_bind": "field_party_2",
        })

    # 3 companions: 3 equal columns (32px clear below "Partner" title)
    for idx, cx in enumerate((750, 922, 1094)):
        w.append({
            "type": "image",
            "rect": [cx - 50, 492, 100, 100],
            "src_bind": f"mod.party.{idx}.icon",
            "need_bind": "field_party_3",
        })
        w.append({
            "type": "label",
            "rect": [cx, 606, 0, 0],
            "align": "center",
            "bind_text": f"mod.party.{idx}.name",
            "text_scale": 4,
            "fit_text": True,
            "text_min_scale": 3,
            "wrap_width": 162,
            "max_lines": 2,
            "line_gap": 4,
            "color": TEXT_PRIMARY,
            "need_bind": "field_party_3",
        })

    # Row 3: Current Area 4 Collectible Counters (hidden in battle)
    w.append({"type": "label", "rect": [36, 708, 0, 0], "text": "Current Area", "text_scale": 5, "color": TEXT_PRIMARY, "need_bind": "field_overworld"})
    area_trackers: list[tuple[str, str, str]] = [
        ("Toads", TOADS_MINT, "toads"),
        ("Holes", CONFETTI_BAR, "holes"),
        ("? Blocks", COINS_GOLD, "blocks"),
        ("Treasures", ACC_LAVENDER, "treasures"),
    ]
    for i, (label, col_hex, cat) in enumerate(area_trackers):
        gx = 32 + i * 297
        gw, gh = 285, 148
        cx = gx + gw // 2
        w.extend(card_9slice([gx, 750, gw, gh], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": "field_overworld"}))
        w.append({
            "type": "value",
            "rect": [cx, 782, 0, 0],
            "align": "center",
            "bind": f"mod.cur_zone.{cat}",
            "max_bind": f"mod.cur_zone.{cat}_max",
            "max_sep": " / ",
            "group": True,
            "text_scale": 6,
            "color": col_hex,
            "need_bind": f"field_cur_zone_{cat}_on",
        })
        w.append({
            "type": "label",
            "rect": [cx, 782, 0, 0],
            "align": "center",
            "text": "-- / --",
            "text_scale": 6,
            "color": TEXT_MUTED,
            "need_bind": f"field_cur_zone_{cat}_off",
        })
        w.append({
            "type": "label",
            "rect": [cx, 840, 0, 0],
            "align": "center",
            "text": label,
            "text_scale": 4,
            "color": col_hex,
            "need_bind": "field_overworld",
        })

    # Battle Zone 2: Adaptive Origami Species Columns (1=880px centered, 2=508px side-by-side, 3+=445px scroll)
    def emit_species_column(g: int, cx: int, cy: int, cw: int, ch: int, mode_tag: str, scroll_id: str | None) -> None:
        gvis = f"btl_{mode_tag}_g{g}_vis"
        sc_extra: dict[str, Any] = {"need_bind": gvis}
        if scroll_id:
            sc_extra["scroll"] = scroll_id

        def with_scroll(gate: str) -> dict[str, Any]:
            d_extra: dict[str, Any] = {"need_bind": gate}
            if scroll_id:
                d_extra["scroll"] = scroll_id
            return d_extra

        # Paper-Craft Card (single crisp outer frame)
        w.extend(card_9slice([cx, cy, cw, ch], CARD_FILL, CARD_BORDER, "card", sc_extra))

        # Threat-colored top accent strip (only for Spiked / Flying / Boss threats)
        for tk, tcol in (
            (1, "#FFE55A62"),
            (2, "#FF48B8F0"),
            (3, "#FFC084FC"),
        ):
            w.append({
                "type": "rect",
                "rect": [cx + 14, cy + 4, cw - 28, 4],
                "color": tcol,
                **with_scroll(f"btl_{mode_tag}_g{g}_t{tk}"),
            })

        # 3-Row Pinned Column Header (flush-left name, generous vertical breathing room)
        # Row 1: Enemy Name (left) + borderless xN Count Badge (right)
        w.append({
            "type": "label",
            "rect": [cx + 22, cy + 20, 0, 0],
            "bind_text": f"mod.btl.group.{g}.name",
            "text_scale": 6,
            "fit_text": True,
            "text_min_scale": 4,
            "wrap_width": cw - 148,
            "max_lines": 1,
            "color": TEXT_PRIMARY,
            **with_scroll(gvis),
        })
        w.extend(card_9slice([cx + cw - 114, cy + 18, 92, 38], INSET_FILL, "", "pill", sc_extra))
        w.append({
            "type": "label",
            "rect": [cx + cw - 68, cy + 25, 0, 0],
            "align": "center",
            "bind_text": f"mod.btl.group.{g}.count_text",
            "text_scale": 5,
            "color": COINS_GOLD,
            **with_scroll(gvis),
        })

        # Row 2: Dedicated ATK line (~10px below name, ~12px above strategy banner)
        w.append({
            "type": "label",
            "rect": [cx + 22, cy + 62, 0, 0],
            "bind_text": f"mod.btl.group.{g}.atk_text",
            "text_scale": 4,
            "color": TEXT_MUTED,
            **with_scroll(gvis),
        })

        # Row 3: Standardized Strategy Pill (borderless for Normal, colored border for threats)
        for tk, fill_c, border_c, text_c in (
            (0, INSET_FILL, "", "#FFCBD5E1"),
            (1, "#FF4E2326", "#FFE55A62", "#FFE55A62"),
            (2, "#FF1C3A4E", "#FF48B8F0", "#FF48B8F0"),
            (3, "#FF3A244E", "#FFC084FC", "#FFE9D5FF"),
        ):
            tgate = f"btl_{mode_tag}_g{g}_t{tk}"
            w.extend(card_9slice([cx + 18, cy + 94, cw - 36, 38], fill_c, border_c, "pill", with_scroll(tgate)))
            w.append({
                "type": "label",
                "rect": [cx + cw // 2, cy + 102, 0, 0],
                "align": "center",
                "bind_text": f"mod.btl.group.{g}.trait_tag",
                "text_scale": 4,
                "color": text_c,
                **with_scroll(tgate),
            })

        # Single-line unit row helper: #N (left) | Segmented HP bar (center) | cur/max (right)
        def emit_unit_row(rx: int, ry: int, rw: int, rh: int, u_idx: int, col_tag: str, compact: bool) -> None:
            uvis = f"btl_{mode_tag}_g{g}_{col_tag}_u{u_idx}_vis"
            uvis_n = f"btl_{mode_tag}_g{g}_{col_tag}_u{u_idx}_vis_n"
            uvis_t = f"btl_{mode_tag}_g{g}_{col_tag}_u{u_idx}_vis_t"
            w.extend(card_9slice([rx, ry, rw, rh], INSET_FILL, "", "subcard", with_scroll(uvis_n)))
            w.extend(card_9slice([rx, ry, rw, rh], "#FF5C282B", "", "subcard", with_scroll(uvis_t)))
            t_scale = 4 if compact else 5
            ty = ry + (18 if compact else 15)
            pad_x = 10 if compact else 16
            id_w = 46 if compact else 60
            hp_w = 60 if compact else 92
            bar_gap = 8 if compact else 16
            w.append({
                "type": "label",
                "rect": [rx + pad_x, ty, 0, 0],
                "bind_text": f"mod.btl.group.{g}.unit.{u_idx}.index_label",
                "text_scale": t_scale,
                "color": TEXT_BODY,
                **with_scroll(uvis),
            })
            w.append({
                "type": "label",
                "rect": [rx + rw - pad_x, ty, 0, 0],
                "align": "right",
                "bind_text": f"mod.btl.group.{g}.unit.{u_idx}.hp_text",
                "text_scale": t_scale,
                "color": TEXT_PRIMARY,
                **with_scroll(uvis),
            })
            bx = rx + pad_x + id_w + bar_gap
            bw = rw - 2 * pad_x - id_w - hp_w - 2 * bar_gap
            bh = 18 if compact else 20
            by = ry + (rh - bh) // 2
            for tier, bar_col in ((0, "#FF34D399"), (1, "#FFF59E0B"), (2, "#FFE55A62")):
                w.extend(rounded_bar(
                    [bx, by, bw, bh],
                    bind=f"mod.btl.group.{g}.unit.{u_idx}.cur_hp",
                    max_bind=f"mod.btl.group.{g}.unit.{u_idx}.max_hp",
                    tint=bar_col,
                    extra=with_scroll(f"btl_{mode_tag}_g{g}_{col_tag}_u{u_idx}_tier{tier}"),
                ))
            for seg_n in (4, 6, 8, 10, 12):
                ngate = f"btl_{mode_tag}_g{g}_{col_tag}_u{u_idx}_seg{seg_n}"
                for k in range(1, seg_n):
                    nx = bx + (bw * k) // seg_n
                    w.append({
                        "type": "rect",
                        "rect": [nx, by + 2, 2, bh - 4],
                        "color": "#CC161311",
                        **with_scroll(ngate),
                    })

        # Stage 1 (1-6 units): single vertical column of 6 single-line rows
        for r in range(6):
            emit_unit_row(cx + 18, cy + 146 + r * 68, cw - 36, 60, r, "c1", compact=False)

        # Stage 2 (7-12 units): 2 columns inside the same card (1-6 left, 7-12 right)
        col_w = (cw - 36 - 12) // 2
        for u_idx in range(12):
            col = u_idx // 6
            row = u_idx % 6
            rx = cx + 18 + col * (col_w + 12)
            ry = cy + 146 + row * 68
            emit_unit_row(rx, ry, col_w, 60, u_idx, "c2", compact=(cw < 520))

    # Mode 1: 1 active species -> single centered 880px wide card
    emit_species_column(0, 180, 212, 880, 580, "m1", None)
    # Mode 2: 2 active species -> 2 equal 508px side-by-side cards (16px gap)
    for g in range(2):
        emit_species_column(g, 104 + g * 524, 212, 508, 580, "m2", None)
    # Mode 3: 3+ active species -> 445px horizontal-scrolling columns (16px gap, 3rd peeks on right)
    for g in range(6):
        emit_species_column(g, 80 + g * 461, 212, 445, 580, "m3", "btl_species")

    # Battle Zone 3: Dynamic Multi-Partner Bottom Strip (0, 1, or 2 partners; y=820..926, h=106)
    # 0 partners: full-width Mario HP
    w.extend(card_9slice([32, 820, 1176, 106], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": "btl_p0"}))
    w.append({"type": "label", "rect": [56, 836, 0, 0], "text": "Mario HP", "text_scale": 6, "color": HP_TEXT, "need_bind": "btl_p0"})
    w.append({"type": "value", "rect": [1180, 834, 0, 0], "align": "right", "bind": "hp", "max_bind": "hp_max", "max_sep": " / ", "text_scale": 6, "color": TEXT_PRIMARY, "need_bind": "btl_p0"})
    w.extend(rounded_bar([56, 884, 1124, 22], bind="hp", max_bind="hp_max", tint=HP_BAR, extra={"need_bind": "btl_p0"}))

    # 1 partner: 2 equal columns (Mario HP | Partner 0 + Active)
    w.extend(card_9slice([32, 820, 580, 106], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": "btl_p1"}))
    w.append({"type": "label", "rect": [56, 836, 0, 0], "text": "Mario HP", "text_scale": 6, "color": HP_TEXT, "need_bind": "btl_p1"})
    w.append({"type": "value", "rect": [588, 834, 0, 0], "align": "right", "bind": "hp", "max_bind": "hp_max", "max_sep": " / ", "text_scale": 6, "color": TEXT_PRIMARY, "need_bind": "btl_p1"})
    w.extend(rounded_bar([56, 884, 532, 22], bind="hp", max_bind="hp_max", tint=HP_BAR, extra={"need_bind": "btl_p1"}))

    w.extend(card_9slice([628, 820, 580, 106], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": "btl_p1"}))
    w.append({"type": "label", "rect": [652, 834, 0, 0], "text": "Battle Partner", "text_scale": 4, "color": PARTNER_TITLE, "need_bind": "btl_p1"})
    w.append({"type": "label", "rect": [652, 868, 0, 0], "bind_text": "mod.btl.partner.0.name", "text_scale": 6, "color": TEXT_PRIMARY, "need_bind": "btl_p1"})
    w.extend(card_9slice([1072, 846, 112, 38], "#FF1F4232", "#FF34D399", "pill", {"need_bind": "btl_p1"}))
    w.append({"type": "label", "rect": [1128, 853, 0, 0], "align": "center", "bind_text": "mod.btl.partner.0.status", "text_scale": 4, "color": "#FF34D399", "need_bind": "btl_p1"})

    # 2 partners: 3 equal columns (Mario HP | Partner 0 | Partner 1)
    w.extend(card_9slice([32, 820, 381, 106], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": "btl_p2"}))
    w.append({"type": "label", "rect": [52, 836, 0, 0], "text": "Mario HP", "text_scale": 5, "color": HP_TEXT, "need_bind": "btl_p2"})
    w.append({"type": "value", "rect": [393, 834, 0, 0], "align": "right", "bind": "hp", "max_bind": "hp_max", "max_sep": " / ", "text_scale": 5, "color": TEXT_PRIMARY, "need_bind": "btl_p2"})
    w.extend(rounded_bar([52, 884, 341, 22], bind="hp", max_bind="hp_max", tint=HP_BAR, extra={"need_bind": "btl_p2"}))

    for p_idx, px in ((0, 429), (1, 827)):
        w.extend(card_9slice([px, 820, 381, 106], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": "btl_p2"}))
        w.append({"type": "label", "rect": [px + 20, 834, 0, 0], "text": "Partner", "text_scale": 4, "color": PARTNER_TITLE, "need_bind": "btl_p2"})
        w.append({"type": "label", "rect": [px + 20, 868, 0, 0], "bind_text": f"mod.btl.partner.{p_idx}.name", "text_scale": 5, "color": TEXT_PRIMARY, "need_bind": "btl_p2"})
        w.extend(card_9slice([px + 258, 846, 102, 36], "#FF1F4232", "#FF34D399", "pill", {"need_bind": "btl_p2"}))
        w.append({"type": "label", "rect": [px + 309, 852, 0, 0], "align": "center", "bind_text": f"mod.btl.partner.{p_idx}.status", "text_scale": 4, "color": "#FF34D399", "need_bind": "btl_p2"})

    w.extend(build_nav_bar("field"))
    w.extend(build_settings_overlay())
    btl_scrolls = [
        {
            "id": "btl_species",
            "rect": [80, 212, 1080, 592],
            "axes": "x",
            "content_w_bind": "mod.btl.scroll_w",
            "show_bind": "mod.in_battle",
            "reset_bind": "mod.btl.wave_cur",
            "fling": True,
            "friction": 0.135,
            "bar": "#FF9B8E82",
            "bar_track": "#2EFFFFFF",
            "bar_w": 6,
        }
    ]
    btl_scrolls.append(build_cheats_scroll_region())
    return {"id": "field", "title": "Field", "scrolls": btl_scrolls, "widgets": w}


# ---------------------------------------------------------------------------
# Page 1: Gear
# ---------------------------------------------------------------------------

def build_weapon_card(x: int, y: int, cat: str, idx: int) -> list[dict[str, Any]]:
    cw, ch = 572, 104
    prefix = f"{cat}{idx}"
    slot_num = idx + 1
    tx = x + 114
    tw = cw - 114 - 22  # 436px
    w: list[dict[str, Any]] = []

    w.extend(card_9slice([x, y, cw, ch], EMPTY_FILL, EMPTY_BORDER, "subcard", {"hide_bind": f"{prefix}.active", "hide_eq": 1}))
    w.append({
        "type": "label",
        "rect": [x + 24, y + 40, 0, 0],
        "text": f"Slot {slot_num}  -  Empty",
        "text_scale": 4,
        "color": TEXT_EMPTY,
        "hide_bind": f"{prefix}.active",
        "hide_eq": 1,
    })

    w.extend(card_9slice([x, y, cw, ch], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": f"{prefix}.active"}))
    w.append({
        "type": "image",
        "rect": [x + 14, y + 10, 84, 84],
        "src_bind": f"mod.equip.{prefix}.icon",
        "need_bind": f"mod_gear_{prefix}_icon_on",
    })
    w.append({
        "type": "label",
        "rect": [tx, y + 18, 0, 0],
        "bind_text": f"mod.equip.{prefix}.name",
        "text_scale": 5,
        "fit_text": True,
        "text_min_scale": 3,
        "wrap_width": tw,
        "max_lines": 1,
        "color": TEXT_BODY,
        "need_bind": f"mod_gear_{prefix}_name_on",
    })
    w.append({
        "type": "label",
        "rect": [tx, y + 18, 0, 0],
        "text_bind": f"equip.{prefix}.item_id",
        "text_map": WEAPON_NAMES,
        "text_scale": 5,
        "fit_text": True,
        "text_min_scale": 3,
        "wrap_width": tw,
        "max_lines": 1,
        "color": TEXT_BODY,
        "need_bind": f"mod_gear_{prefix}_name_fb",
    })
    w.append({
        "type": "value",
        "rect": [tx, y + 20, 0, 0],
        "text": "ID ",
        "bind": f"equip.{prefix}.item_id",
        "text_scale": 4,
        "color": TEXT_MUTED,
        "need_bind": f"mod_gear_{prefix}_name_unk",
    })

    # Metadata row: Damage + trait tag (left) and hits remaining (right)
    w.append({
        "type": "label",
        "rect": [tx, y + 60, 0, 0],
        "bind_text": f"mod.equip.{prefix}.stats",
        "text_scale": 4,
        "fit_text": True,
        "text_min_scale": 3,
        "wrap_width": 290,
        "max_lines": 1,
        "color": TEXT_MUTED,
        "need_bind": f"{prefix}.active",
    })
    for gate_suffix, hits_col in (
        ("hits_inf", DUR_GREEN_TXT),
        ("hits_risk", DUR_RED_TXT),
        ("hits_norm", TEXT_BODY),
    ):
        w.append({
            "type": "label",
            "rect": [x + cw - 22, y + 60, 0, 0],
            "align": "right",
            "bind_text": f"mod.equip.{prefix}.hits",
            "text_scale": 4,
            "color": hits_col,
            "need_bind": f"mod_gear_{prefix}_{gate_suffix}",
        })
    return w


def build_gear_page() -> dict[str, Any]:
    w: list[dict[str, Any]] = []
    w.extend(build_area_header())

    w.append({"type": "label", "rect": [44, 152, 0, 0], "text": "Hammers", "text_scale": 5, "color": HAMMER_TITLE})
    w.append({"type": "label", "rect": [648, 152, 0, 0], "text": "Boots", "text_scale": 5, "color": BOOTS_TITLE})

    for i in range(4):
        cy = 200 + i * 116
        w.extend(build_weapon_card(32, cy, "hammer", i))
        w.extend(build_weapon_card(636, cy, "boots", i))

    w.append({"type": "label", "rect": [44, 686, 0, 0], "text": "Equipped Accessories", "text_scale": 5, "color": ACC_LAVENDER})
    w.append({
        "type": "value",
        "rect": [1196, 690, 0, 0],
        "align": "right",
        "bind": "equip.amulet_count",
        "suffix": " / 6",
        "text_scale": 4,
        "color": TEXT_MUTED,
    })

    for i in range(6):
        ax, ay, aw, ah = 32 + i * 198, 734, 186, 186
        cx = ax + aw // 2
        bind_active = f"amulet{i}.active"

        w.extend(card_9slice([ax, ay, aw, ah], EMPTY_FILL, EMPTY_BORDER, "subcard", {"hide_bind": bind_active, "hide_eq": 1}))
        w.append({
            "type": "label",
            "rect": [cx, ay + 82, 0, 0],
            "align": "center",
            "text": "Empty",
            "text_scale": 3,
            "color": TEXT_EMPTY,
            "hide_bind": bind_active,
            "hide_eq": 1,
        })

        w.extend(card_9slice([ax, ay, aw, ah], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": bind_active}))
        w.append({
            "type": "image",
            "rect": [ax + (aw - 64) // 2, ay + 16, 64, 64],
            "src_bind": f"mod.equip.amulet{i}.icon",
            "need_bind": f"mod_gear_amulet{i}_icon_on",
        })
        w.append({
            "type": "label",
            "rect": [cx, ay + 96, 0, 0],
            "align": "center",
            "bind_text": f"mod.equip.amulet{i}.name",
            "text_scale": 3,
            "wrap_width": 170,
            "max_lines": 3,
            "line_gap": 6,
            "color": ACC_NAME_TEXT,
            "need_bind": f"mod_gear_amulet{i}_name_on",
        })
        w.append({
            "type": "label",
            "rect": [cx, ay + 96, 0, 0],
            "align": "center",
            "text_bind": f"equip.amulet{i}.item_id",
            "text_map": ACCESSORY_NAMES,
            "text_scale": 3,
            "wrap_width": 170,
            "max_lines": 3,
            "line_gap": 6,
            "color": ACC_NAME_TEXT,
            "need_bind": f"mod_gear_amulet{i}_name_fb",
        })
        w.append({
            "type": "value",
            "rect": [cx, ay + 102, 0, 0],
            "align": "center",
            "text": "ID ",
            "bind": f"equip.amulet{i}.item_id",
            "text_scale": 3,
            "color": ACC_LAVENDER,
            "need_bind": f"mod_gear_amulet{i}_name_unk",
        })

    w.extend(build_nav_bar("gear"))
    w.extend(build_settings_overlay())
    return {"id": "gear", "title": "Gear", "scrolls": [build_cheats_scroll_region()], "widgets": w}


# ---------------------------------------------------------------------------
# Page 2: Context-Aware Map (Region [W1..W6] | World)
# ---------------------------------------------------------------------------

def build_zone_node(
    x: int,
    y: int,
    w_px: int,
    h_px: int,
    title: str,
    subtitle: str,
    accent_color: str,
    active_fill: str,
    region_gate: str,
    active_bind: str | None,
) -> list[dict[str, Any]]:
    """Emit a clean-room region zone node gated by region_gate, highlighting when active_bind."""
    out: list[dict[str, Any]] = []

    # Base card (always visible when region is shown)
    out.extend(card_9slice([x, y, w_px, h_px], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": region_gate}))
    if active_bind:
        # Highlighted overlay when player is physically in this zone (and region is shown)
        here_gate = f"{region_gate}__{active_bind}"
        out.extend(card_9slice([x, y, w_px, h_px], active_fill, accent_color, "subcard", {"need_bind": here_gate}))
        out.extend(card_9slice([x + w_px - 74, y + 12, 60, 24], accent_color, "", "pill", {"need_bind": here_gate}))
        out.append({
            "type": "label",
            "rect": [x + w_px - 44, y + 17, 0, 0],
            "align": "center",
            "text": "HERE",
            "text_scale": 3,
            "color": "#FF151210",
            "need_bind": here_gate,
        })

    # Small colored zone dot
    out.extend(card_9slice([x + 16, y + 19, 14, 14], accent_color, "", "pill", {"need_bind": region_gate}))

    # Zone title
    out.append({
        "type": "label",
        "rect": [x + 38, y + 15, 0, 0],
        "text": title,
        "text_scale": 4,
        "fit_text": True,
        "text_min_scale": 3,
        "wrap_width": w_px - (116 if active_bind else 50),
        "max_lines": 1,
        "color": TEXT_PRIMARY,
        "need_bind": region_gate,
    })

    if subtitle:
        out.append({
            "type": "label",
            "rect": [x + 18, y + 54, 0, 0],
            "text": subtitle,
            "text_scale": 3,
            "fit_text": True,
            "text_min_scale": 2,
            "wrap_width": w_px - 32,
            "max_lines": 1,
            "color": TEXT_MUTED,
            "need_bind": region_gate,
        })
    return out


def build_world_overview_node(
    x: int,
    y: int,
    w_px: int,
    h_px: int,
    title: str,
    subtitle: str,
    accent_color: str,
    active_fill: str,
    active_bind: str,
    tap_action: str,
) -> list[dict[str, Any]]:
    """Emit one tappable Streamer/Hub node on the World Overview (visible when map.is_world)."""
    out: list[dict[str, Any]] = []
    here_gate = f"world_here_{active_bind.split('.')[-1]}"

    out.extend(card_9slice([x, y, w_px, h_px], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": "map.is_world"}))
    out.extend(card_9slice([x, y, w_px, h_px], active_fill, accent_color, "subcard", {"need_bind": here_gate}))

    out.extend(card_9slice([x + 18, y + 22, 16, 16], accent_color, "", "pill", {"need_bind": "map.is_world"}))
    out.append({
        "type": "label",
        "rect": [x + 44, y + 18, 0, 0],
        "text": title,
        "text_scale": 4,
        "fit_text": True,
        "text_min_scale": 3,
        "wrap_width": w_px - 114,
        "max_lines": 1,
        "color": TEXT_PRIMARY,
        "need_bind": "map.is_world",
    })

    out.extend(card_9slice([x + w_px - 76, y + 15, 62, 26], accent_color, "", "pill", {"need_bind": here_gate}))
    out.append({
        "type": "label",
        "rect": [x + w_px - 45, y + 21, 0, 0],
        "align": "center",
        "text": "HERE",
        "text_scale": 3,
        "color": "#FF151210",
        "need_bind": here_gate,
    })

    out.append({
        "type": "label",
        "rect": [x + 20, y + 60, 0, 0],
        "text": subtitle,
        "text_scale": 3,
        "fit_text": True,
        "text_min_scale": 2,
        "wrap_width": w_px - 36,
        "max_lines": 1,
        "color": TEXT_MUTED,
        "need_bind": "map.is_world",
    })

    # Transparent tap target covering the whole node (only active while World view is visible)
    out.append({
        "type": "rect",
        "rect": [x, y, w_px, h_px],
        "bg": "#00000000",
        "color": "#00000000",
        "frame": 0,
        "on_tap": tap_action,
        "need_bind": "map.is_world",
    })
    return out


def build_map_page() -> dict[str, Any]:
    w: list[dict[str, Any]] = []
    w.extend(build_area_header())

    # Outer Map Card (y=112..928, h=816)
    w.extend(card_9slice([32, 112, 1176, 816], CARD_FILL, CARD_BORDER, "card"))

    # Left Vertical Region Selector Tabs: Red | Blue | Yellow | Purple | Green | Final
    # Respects Show unvisited areas via mod.r.w{sid}.show_tab
    streamers = [
        (1, "Red", "#FFC93B43"),
        (2, "Blue", "#FF2E86B8"),
        (3, "Yellow", "#FFD49B2A"),
        (4, "Purple", "#FF7F52B3"),
        (5, "Green", "#FF2D9E6E"),
        (6, "Final", "#FFB88D2A"),
    ]
    for idx, (sid, slabel, scol) in enumerate(streamers):
        tx = 52
        ty = 116 + idx * 136
        tw, th = 172, 122
        gate_on = f"map_tab_{sid}_on"
        gate_off = f"map_tab_{sid}_off"
        w.extend(rounded_button(
            wid=f"map_tab_on_{sid}",
            rect=[tx, ty, tw, th],
            text=slabel,
            on_tap=f"map_jump_w{sid}",
            text_scale=4,
            text_color="#FFFFF8EE",
            fill=scol,
            border="",
            kind="pill",
            extra={"need_bind": gate_on},
        ))
        w.extend(rounded_button(
            wid=f"map_tab_off_{sid}",
            rect=[tx, ty, tw, th],
            text=slabel,
            on_tap=f"map_jump_w{sid}",
            text_scale=4,
            text_color=TEXT_MUTED,
            fill=INSET_FILL,
            border=INSET_BORDER,
            kind="pill",
            extra={"need_bind": gate_off},
        ))

    # Right Map Canvas Container ([240, 126, 948, 704])
    w.extend(card_9slice([240, 126, 948, 704], INSET_FILL, INSET_BORDER, "subcard", {"need_bind": "mod.map.unlocked"}))

    # Official RomFS Composited Region Map (713x582 native aspect ratio -> 840x686 centered inside canvas)
    img_w, img_h = 840, 686
    img_x = 240 + (948 - img_w) // 2
    img_y = 126 + (704 - img_h) // 2
    w.append({
        "type": "image",
        "id": "region_map_art",
        "rect": [img_x, img_y, img_w, img_h],
        "src_bind": "mod.map.bg_icon",
        "src_hold": False,
        "need_bind": "mod.map.unlocked",
    })

    # Muted unvisited dots, solid filled red unselected pins, larger gold selected pin, and floating labels (0..10)
    muted_sz = 24
    pin_sz = 38
    sel_sz = 44
    hit_sz = 46
    for p in range(11):
        vis_bind = f"mod.map.pin.{p}.visited"
        muted_bind = f"mod.map.pin.{p}.muted"
        unsel_bind = f"mod.map.pin.{p}.unselected"
        sel_bind = f"mod.map.pin.{p}.selected"
        px_bind = f"mod.map.pin.{p}.x"
        py_bind = f"mod.map.pin.{p}.y"
        lx_bind = f"mod.map.pin.{p}.lbl_x"
        ly_bind = f"mod.map.pin.{p}.lbl_y"
        # Muted unvisited node dot (labels & tap hitboxes stay hidden)
        w.append({
            "type": "image",
            "id": f"map_pin_muted_{p}",
            "rect": [img_x - muted_sz // 2, img_y - muted_sz // 2, muted_sz, muted_sz],
            "x_bind": px_bind,
            "x_scale": img_w,
            "y_bind": py_bind,
            "y_scale": img_h,
            "src": "module:tok:ui/pin_muted",
            "need_bind": muted_bind,
        })
        # Unselected node (solid filled red circle with white/dark stroke)
        w.append({
            "type": "image",
            "id": f"map_pin_img_{p}",
            "rect": [img_x - pin_sz // 2, img_y - pin_sz // 2, pin_sz, pin_sz],
            "x_bind": px_bind,
            "x_scale": img_w,
            "y_bind": py_bind,
            "y_scale": img_h,
            "src": "module:tok:ui/pin_red",
            "need_bind": unsel_bind,
        })
        # Selected node highlight (larger gold-filled ring #F5C242)
        w.append({
            "type": "image",
            "id": f"map_pin_sel_ring_{p}",
            "rect": [img_x - sel_sz // 2, img_y - sel_sz // 2, sel_sz, sel_sz],
            "x_bind": px_bind,
            "x_scale": img_w,
            "y_bind": py_bind,
            "y_scale": img_h,
            "src": "module:tok:ui/pin_gold",
            "need_bind": sel_bind,
        })
        # Gold-accented pill background behind selected pin's floating label only
        w.extend(card_9slice(
            [img_x - 124, img_y - 49, 248, 30],
            "#E81C1710",
            "#FFF5C242",
            "pill",
            {
                "x_bind": lx_bind,
                "x_scale": img_w,
                "y_bind": ly_bind,
                "y_scale": img_h,
                "need_bind": sel_bind,
            },
        ))
        # Floating dark-outlined white zone name label near each visited node
        w.append({
            "type": "label",
            "id": f"map_pin_lbl_{p}",
            "rect": [img_x, img_y - 42, 0, 0],
            "align": "center",
            "x_bind": lx_bind,
            "x_scale": img_w,
            "y_bind": ly_bind,
            "y_scale": img_h,
            "bind_text": f"mod.map.pin.{p}.name",
            "text_scale": 3,
            "color": "#FFFFFFFF",
            "outline": "#FF12100E",
            "outline_px": 3,
            "need_bind": vis_bind,
        })
        w.append({
            "type": "button",
            "id": f"map_pin_hit_{p}",
            "rect": [img_x - hit_sz // 2, img_y - hit_sz // 2, hit_sz, hit_sz],
            "x_bind": px_bind,
            "x_scale": img_w,
            "y_bind": py_bind,
            "y_scale": img_h,
            "bg": "#00000000",
            "color": "#00000000",
            "frame": 0,
            "on_tap": f"map_tap_pin_{p}",
            "need_bind": vis_bind,
        })

    # Live Mario position marker (CurrentIcon 40x40 -> 44x44 centered at normalized marker_x, marker_y)
    marker_sz = 44
    w.append({
        "type": "image",
        "id": "region_map_marker",
        "rect": [img_x - marker_sz // 2, img_y - marker_sz // 2, marker_sz, marker_sz],
        "x_bind": "mod.map.marker_x",
        "x_scale": img_w,
        "y_bind": "mod.map.marker_y",
        "y_scale": img_h,
        "src": "module:tok:map/info/CurrentIcon",
        "need_bind": "mod.map.marker_visible",
    })

    # Top-right interactive map zoom & Follow overlay controls inside canvas ([982..1176, y=138])
    w.extend(rounded_button(
        wid="map_zoom_out_btn",
        rect=[982, 138, 42, 42],
        text="-",
        on_tap="map_zoom_out",
        text_scale=5,
        text_color=TEXT_PRIMARY,
        fill="#E01A1512",
        border="#FF6E6359",
        kind="pill",
        extra={"need_bind": "mod.map.unlocked"},
    ))
    w.extend(rounded_button(
        wid="map_zoom_in_btn",
        rect=[1032, 138, 42, 42],
        text="+",
        on_tap="map_zoom_in",
        text_scale=5,
        text_color=TEXT_PRIMARY,
        fill="#E01A1512",
        border="#FF6E6359",
        kind="pill",
        extra={"need_bind": "mod.map.unlocked"},
    ))
    w.extend(rounded_button(
        wid="map_follow_off_btn",
        rect=[1082, 138, 94, 42],
        text="Follow",
        on_tap="map_toggle_follow",
        text_scale=4,
        text_color=TEXT_PRIMARY,
        fill="#E01A1512",
        border="#FF6E6359",
        kind="pill",
        extra={"need_bind": "map_follow_off"},
    ))
    w.extend(rounded_button(
        wid="map_follow_on_btn",
        rect=[1082, 138, 94, 42],
        text="Fit",
        on_tap="map_toggle_follow",
        text_scale=4,
        text_color="#FF151210",
        fill=COINS_GOLD,
        border="",
        kind="pill",
        extra={"need_bind": "map_follow_on"},
    ))

    # Bottom info bar inside map frame ([252, 842, 924, 72]): always show 4 pills ("--" when total == 0)
    w.extend(card_9slice([252, 842, 924, 72], "#E8161311", "#FFF5C242", "pill", {"need_bind": "mod.map.sel.visible"}))
    callout_stats = [
        ("toads", "Toads", "mod.map.sel.toads", "mod.map.sel.toads_max", TOADS_MINT, "#FF264739"),
        ("holes", "Holes", "mod.map.sel.holes", "mod.map.sel.holes_max", CONFETTI_BAR, "#FF204250"),
        ("blocks", "? Block", "mod.map.sel.blocks", "mod.map.sel.blocks_max", COINS_GOLD, "#FF4A3D1D"),
        ("treasures", "Treasures", "mod.map.sel.treasures", "mod.map.sel.treasures_max", ACC_LAVENDER, "#FF413054"),
    ]
    for i, (cat, slabel, s_bind, s_max, scol, sborder) in enumerate(callout_stats):
        sx = 264 + i * 227
        sw = 219
        w.extend(card_9slice([sx, 850, sw, 56], "#FF14110F", sborder, "pill", {"need_bind": "mod.map.sel.visible"}))
        w.append({
            "type": "label",
            "rect": [sx + 12, 867, 0, 0],
            "text": slabel,
            "text_scale": 3,
            "color": scol,
            "need_bind": "mod.map.sel.visible",
        })
        w.append({
            "type": "value",
            "rect": [sx + sw - 12, 863, 0, 0],
            "align": "right",
            "bind": s_bind,
            "max_bind": s_max,
            "max_sep": "/",
            "text_scale": 4,
            "color": TEXT_PRIMARY,
            "need_bind": f"map_sel_{cat}_on",
        })
        w.append({
            "type": "label",
            "rect": [sx + sw - 12, 863, 0, 0],
            "align": "right",
            "text": "--",
            "text_scale": 4,
            "color": TEXT_MUTED,
            "need_bind": f"map_sel_{cat}_off",
        })

    # Locked state overlay when World Map / Sea Chart is not yet unlocked
    w.extend(card_9slice([48, 118, 1144, 800], CARD_FILL, "", "subcard", {"need_bind": "mod_map_locked"}))
    w.extend(card_9slice([52, 126, 1136, 788], INSET_FILL, INSET_BORDER, "subcard", {"need_bind": "mod_map_locked"}))
    w.append({
        "type": "label",
        "rect": [620, 500, 0, 0],
        "align": "center",
        "text": "Map Not Yet Available",
        "text_scale": 8,
        "color": TEXT_MUTED,
        "need_bind": "mod_map_locked",
    })

    w.extend(build_nav_bar("map"))
    w.extend(build_settings_overlay())
    return {"id": "map", "title": "Map", "scrolls": [build_cheats_scroll_region()], "widgets": w}


# ---------------------------------------------------------------------------
# Page 3: Progress (Global Totals Top Row + Scrollable 4-Stat Region List)
# ---------------------------------------------------------------------------

def build_progress_page() -> dict[str, Any]:
    w: list[dict[str, Any]] = []
    w.extend(build_area_header())

    # ---- TOP STRIP: "All Collectables" Header + 4 Global Cards (y=112..252) ----
    w.append({"type": "label", "rect": [36, 112, 0, 0], "text": "All Collectables", "text_scale": 5, "color": TEXT_PRIMARY})

    global_trackers: list[tuple[str, str, str, str]] = [
        ("Toads", TOADS_MINT, "mod.global.toads", "mod.global.toads_max"),
        ("Holes", CONFETTI_BAR, "mod.global.holes", "mod.global.holes_max"),
        ("? Blocks", COINS_GOLD, "mod.global.blocks", "mod.global.blocks_max"),
        ("Treasures", ACC_LAVENDER, "mod.global.treasures", "mod.global.treasures_max"),
    ]
    for i, (label, col_hex, live_bind, max_bind) in enumerate(global_trackers):
        gx = 32 + i * 297
        gw, gh = 285, 100
        cx = gx + gw // 2
        w.extend(card_9slice([gx, 152, gw, gh], CARD_FILL, CARD_BORDER, "subcard"))
        w.append({
            "type": "value",
            "rect": [cx, 170, 0, 0],
            "align": "center",
            "bind": live_bind,
            "max_bind": max_bind,
            "max_sep": " / ",
            "group": True,
            "text_scale": 5,
            "color": col_hex,
            "need_bind": max_bind,
        })
        w.append({
            "type": "label",
            "rect": [cx, 170, 0, 0],
            "align": "center",
            "text": "-- / --",
            "text_scale": 5,
            "color": TEXT_MUTED,
            "hide_bind": "mod.ready",
            "hide_eq": 1,
        })
        w.append({
            "type": "label",
            "rect": [cx, 210, 0, 0],
            "align": "center",
            "text": label,
            "text_scale": 4,
            "color": col_hex,
        })

    # ---- REGION COMPLETION (no outer container card; rows sit directly on background) ----
    w.append({"type": "label", "rect": [36, 276, 0, 0], "text": "Region Completion", "text_scale": 5, "color": TEXT_PRIMARY})

    # Streamer Selector Pills: Red | Blue | Yellow | Purple | Green | Final (y=316..384, h=68)
    streamers = [
        (1, "Red", "Red Streamer", "#FFC93B43", "#FF6E2E33"),
        (2, "Blue", "Blue Streamer", "#FF2E86B8", "#FF265572"),
        (3, "Yellow", "Yellow Streamer", "#FFD49B2A", "#FF6E5320"),
        (4, "Purple", "Purple Streamer", "#FF7F52B3", "#FF4E366D"),
        (5, "Green", "Green Streamer", "#FF2D9E6E", "#FF235E45"),
        (6, "Final", "Final Area", "#FFB88D2A", "#FF6B5320"),
    ]
    for idx, (sid, slabel, _sfull, scol, _sborder) in enumerate(streamers):
        sx = 32 + idx * 198
        sw, sh = 186, 68
        gate_on = f"prog_tab_{sid}_on"
        gate_off = f"prog_tab_{sid}_off"
        act = f"prog_show_w{sid}"

        w.extend(rounded_button(
            wid=f"prog_tab_on_{sid}",
            rect=[sx, 316, sw, sh],
            text=slabel,
            on_tap=act,
            text_scale=5,
            text_color="#FFFFF8EE",
            fill=scol,
            border="",
            kind="pill",
            extra={"need_bind": gate_on},
        ))
        w.extend(rounded_button(
            wid=f"prog_tab_off_{sid}",
            rect=[sx, 316, sw, sh],
            text=slabel,
            on_tap=act,
            text_scale=5,
            text_color=TEXT_MUTED,
            fill="",
            border="#FF6E6359",
            kind="pill",
            extra={"need_bind": gate_off},
        ))

    # Native Scrollable Single-Column Zone List (viewport y=400..928, h=528; row_h=176 -> 3 exact cards)
    scroll_id = "prog_zones"
    scrolls = [
        {
            "id": scroll_id,
            "rect": [32, 400, 1176, 528],
            "count_bind": "mod.prog.zone_count",
            "row_h": 176,
            "cols": 1,
            "pad": 0,
            "reset_bind": "mod.prog.active_region",
            "fling": True,
            "friction": 0.135,
            "bar": "#FF9B8E82",
            "bar_track": "#2EFFFFFF",
            "bar_w": 8,
        }
    ]

    stat_cols = [
        ("Toads", TOADS_MINT, "#FF264739"),
        ("Holes", CONFETTI_BAR, "#FF204250"),
        ("? Blocks", COINS_GOLD, "#FF4A3D1D"),
        ("Treasures", ACC_LAVENDER, "#FF413054"),
    ]
    cat_keys = ["toads", "holes", "blocks", "treasures"]

    # Sequentially packed dynamic slots (0..11) — zero blank row gaps when unvisited zones are hidden
    for s in range(12):
        ax = 32
        ay = 400 + s * 176
        aw, ah = 1156, 160
        vis_bind = f"mod.prog.slot.{s}.visible"
        plain_gate = f"prog_slot_{s}_plain"
        all_gate = f"prog_slot_{s}_all"
        here_gate = f"prog_slot_{s}_here"

        w.extend(card_9slice([ax, ay, aw, ah], CARD_FILL, CARD_BORDER, "subcard", {"need_bind": plain_gate, "scroll": scroll_id, "repeat": 1}))
        w.extend(card_9slice([ax, ay, aw, ah], SUBCARD_FILL, "#FF7E6B58", "subcard", {"need_bind": all_gate, "scroll": scroll_id, "repeat": 1}))
        w.extend(card_9slice([ax, ay, aw, ah], "#FF3A311D", COINS_GOLD, "subcard", {"need_bind": here_gate, "scroll": scroll_id, "repeat": 1}))
        w.extend(card_9slice([ax + aw - 108, ay + 12, 84, 34], COINS_GOLD, "", "pill", {"need_bind": here_gate, "scroll": scroll_id, "repeat": 1}))
        w.append({
            "type": "label",
            "rect": [ax + aw - 66, ay + 17, 0, 0],
            "align": "center",
            "text": "HERE",
            "text_scale": 4,
            "color": "#FF151210",
            "need_bind": here_gate,
            "scroll": scroll_id,
            "repeat": 1,
        })

        # Line 1: Zone Name
        w.append({
            "type": "label",
            "rect": [ax + 24, ay + 14, 0, 0],
            "bind_text": f"mod.prog.slot.{s}.name",
            "text_scale": 5,
            "fit_text": True,
            "text_min_scale": 4,
            "wrap_width": 980,
            "max_lines": 1,
            "color": TEXT_PRIMARY,
            "need_bind": vis_bind,
            "scroll": scroll_id,
            "repeat": 1,
        })

        # Line 2: 4 Color-Coded Pills (full 86px height; All Areas keeps subheaders, individual zones center fractions)
        val_y = 12 if s == 0 else 32
        for col_idx, (col_title, col_tint, pill_border) in enumerate(stat_cols):
            cat = cat_keys[col_idx]
            px = ax + 24 + col_idx * 281
            py = ay + 58
            pw, ph = 270, 86
            cx = px + pw // 2
            on_gate = f"prog_slot_{s}_{cat}_on"
            off_gate = f"prog_slot_{s}_{cat}_off"
            w.extend(card_9slice([px, py, pw, ph], INSET_FILL, pill_border, "pill", {"need_bind": vis_bind, "scroll": scroll_id, "repeat": 1}))
            w.append({
                "type": "value",
                "rect": [cx, py + val_y, 0, 0],
                "align": "center",
                "bind": f"mod.prog.slot.{s}.{cat}",
                "max_bind": f"mod.prog.slot.{s}.{cat}_max",
                "max_sep": " / ",
                "text_scale": 5,
                "color": TEXT_PRIMARY,
                "need_bind": on_gate,
                "scroll": scroll_id,
                "repeat": 1,
            })
            w.append({
                "type": "label",
                "rect": [cx, py + val_y, 0, 0],
                "align": "center",
                "text": "--",
                "text_scale": 5,
                "color": TEXT_MUTED,
                "need_bind": off_gate,
                "scroll": scroll_id,
                "repeat": 1,
            })
            if s == 0:
                w.append({
                    "type": "label",
                    "rect": [cx, py + 48, 0, 0],
                    "align": "center",
                    "text": col_title,
                    "text_scale": 4,
                    "color": col_tint,
                    "need_bind": all_gate,
                    "scroll": scroll_id,
                    "repeat": 1,
                })

    scrolls.append(build_cheats_scroll_region())
    w.extend(build_nav_bar("progress"))
    w.extend(build_settings_overlay())
    return {"id": "progress", "title": "Progress", "scrolls": scrolls, "widgets": w}


# ---------------------------------------------------------------------------
# Derived Expressions & Manifest Assembly
# ---------------------------------------------------------------------------

def build_derived() -> list[dict[str, Any]]:
    world_known_expr = " || ".join(f"area.world_u16 == {k}" for k in WORLD_NAMES)
    area_known_expr = " || ".join(f"area.map_id4 == {k}" for k in AREA_NAMES)

    w0 = pack_u16("W0")
    w1 = pack_u16("W1")
    w2 = pack_u16("W2")
    w3 = pack_u16("W3")
    w4 = pack_u16("W4")
    w5 = pack_u16("W5")
    w6 = pack_u16("W6")
    w7 = pack_u16("W7")

    d: list[dict[str, Any]] = [
        {"name": "hp_pct", "expr": "round(clamp(hp * 100 / max(hp_max, 1), 0, 100))"},
        {"name": "confetti_pct", "expr": "round(clamp(confetti * 100 / max(confetti_max, 1), 0, 100))"},
        {
            "name": "equip.amulet_count",
            "expr": " + ".join(f"(equip.amulet{i}.bag_idx >= 0 ? 1 : 0)" for i in range(6)),
        },
        {"name": "area.world_known", "expr": f"({world_known_expr}) ? 1 : 0"},
        {"name": "area.name_known", "expr": f"({area_known_expr}) ? 1 : 0"},
        {"name": "hdr_w0", "expr": f"area.world_u16 == {w0} ? 1 : 0"},
        {"name": "hdr_w1", "expr": f"(area.world_u16 == {w1} || area.world_u16 == {w7}) ? 1 : 0"},
        {"name": "hdr_w2", "expr": f"area.world_u16 == {w2} ? 1 : 0"},
        {"name": "hdr_w3", "expr": f"area.world_u16 == {w3} ? 1 : 0"},
        {"name": "hdr_w4", "expr": f"area.world_u16 == {w4} ? 1 : 0"},
        {"name": "hdr_w5", "expr": f"area.world_u16 == {w5} ? 1 : 0"},
        {"name": "hdr_w6", "expr": f"area.world_u16 == {w6} ? 1 : 0"},
    ]

    for k in range(1, 7):
        d.append({"name": f"map.show_w{k}", "expr": f"(mod.map.unlocked && mod.map.active_region == {k}) ? 1 : 0"})
        d.append({"name": f"map_tab_{k}_on", "expr": f"(mod.map.unlocked && mod.map.active_region == {k} && mod.r.w{k}.show_tab) ? 1 : 0"})
        d.append({"name": f"map_tab_{k}_off", "expr": f"(mod.map.unlocked && mod.map.active_region != {k} && mod.r.w{k}.show_tab) ? 1 : 0"})
        d.append({"name": f"prog_tab_{k}_on", "expr": f"(mod.prog.active_region == {k} && mod.r.w{k}.show_tab) ? 1 : 0"})
        d.append({"name": f"prog_tab_{k}_off", "expr": f"(mod.prog.active_region != {k} && mod.r.w{k}.show_tab) ? 1 : 0"})

    d.append({"name": "field_overworld", "expr": "!mod.in_battle ? 1 : 0"})
    for cat in ("toads", "holes", "blocks", "treasures"):
        d.append({"name": f"cur_zone_{cat}_off", "expr": f"mod.cur_zone.{cat}_max <= 0 ? 1 : 0"})
        d.append({"name": f"field_cur_zone_{cat}_on", "expr": f"(!mod.in_battle && mod.cur_zone.{cat}_max > 0) ? 1 : 0"})
        d.append({"name": f"field_cur_zone_{cat}_off", "expr": f"(!mod.in_battle && mod.cur_zone.{cat}_max <= 0) ? 1 : 0"})
    d.append({"name": "field_party_0", "expr": "(!mod.in_battle && mod.party.count <= 0) ? 1 : 0"})
    d.append({"name": "field_party_1", "expr": "(!mod.in_battle && mod.party.count == 1) ? 1 : 0"})
    d.append({"name": "field_party_2", "expr": "(!mod.in_battle && mod.party.count == 2) ? 1 : 0"})
    d.append({"name": "field_party_3", "expr": "(!mod.in_battle && mod.party.count >= 3) ? 1 : 0"})
    for i in range(4):
        vis = f"mod.btl.enemy.{i}.visible"
        d.append({"name": f"btl_enemy_{i}_normal", "expr": f"({vis} && mod.btl.enemy.{i}.badge == 0) ? 1 : 0"})
        d.append({"name": f"btl_enemy_{i}_spiked", "expr": f"({vis} && mod.btl.enemy.{i}.badge == 1) ? 1 : 0"})
        d.append({"name": f"btl_enemy_{i}_flying", "expr": f"({vis} && mod.btl.enemy.{i}.badge == 2) ? 1 : 0"})

    # Per-zone live match flags + combined region/progress HERE gates
    zone_codes = [
        (1, "w1c1", "W1C1"), (1, "w1g1", "W1G1"), (1, "w1c2", "W1C2"), (1, "w1g2", "W1G2"),
        (1, "w1g3", "W1G3"), (1, "w1c3", "W1C3"), (1, "w1c4", "W1C4"),
        (2, "w2g1", "W2G1"), (2, "w2c1", "W2C1"), (2, "w2c2", "W2C2"), (2, "w2c3", "W2C3"),
        (2, "w2g2", "W2G2"), (2, "w2c4", "W2C4"), (2, "w2c5", "W2C5"),
        (3, "w3g1", "W3G1"), (3, "w3c1", "W3C1"), (3, "w3g3", "W3G3"), (3, "w3g2", "W3G2"),
        (3, "w3c2", "W3C2"), (3, "w3c3", "W3C3"), (3, "w3c4", "W3C4"),
        (4, "w4g1", "W4G1"), (4, "w4c1", "W4C1"), (4, "w4c2", "W4C2"), (4, "w4c3", "W4C3"),
        (5, "w5g1", "W5G1"), (5, "w5c1", "W5C1"), (5, "w5c2", "W5C2"), (5, "w5c3", "W5C3"),
        (6, "w6c1", "W6C1"), (6, "w6c2", "W6C2"),
    ]
    for wid, zkey, code in zone_codes:
        p32 = pack_u32(code)
        if zkey == "w1g1":
            expr = f"(area.map_id4 == {p32} || area.world_u16 == {w7}) ? 1 : 0"
        else:
            expr = f"area.map_id4 == {p32} ? 1 : 0"
        d.append({"name": f"zone.{zkey}", "expr": expr})
        d.append({"name": f"map.show_w{wid}__zone.{zkey}", "expr": f"(map.show_w{wid} && zone.{zkey}) ? 1 : 0"})
        d.append({"name": f"prog_here_{wid}_{zkey}", "expr": f"(prog.show_w{wid} && zone.{zkey}) ? 1 : 0"})

    # Null-terminated inline ASCII chains
    d.append({"name": "course_ch0", "expr": "area.course_b0"})
    for i in range(1, 4):
        d.append({"name": f"course_ch{i}", "expr": f"course_ch{i - 1} > 0 ? area.course_b{i} : 0"})
    d.append({"name": "map_ch0", "expr": "area.map_b0"})
    for i in range(1, 24):
        d.append({"name": f"map_ch{i}", "expr": f"map_ch{i - 1} > 0 ? area.map_b{i} : 0"})

    # Weapon & Accessory derived flags
    for cat in ("hammer", "boots"):
        for i in range(4):
            p = f"{cat}{i}"
            ep = f"equip.{p}"
            d.extend([
                {"name": f"{p}.active", "expr": f"{ep}.bag_idx >= 0 ? 1 : 0"},
                {"name": f"{p}.known_id", "expr": f"{ep}.bag_idx >= 0 && {ep}.item_id >= 27 && {ep}.item_id <= 44 ? 1 : 0"},
                {"name": f"{p}.unknown_id", "expr": f"{ep}.bag_idx >= 0 && ({ep}.item_id < 27 || {ep}.item_id > 44) ? 1 : 0"},
                {"name": f"{p}.is_base", "expr": f"{ep}.bag_idx >= 0 && ({ep}.item_id == 27 || {ep}.item_id == 28) ? 1 : 0"},
                {"name": f"{p}.is_fresh", "expr": f"{ep}.bag_idx >= 0 && {ep}.item_id != 27 && {ep}.item_id != 28 && {ep}.used_endurance <= 0 ? 1 : 0"},
                {"name": f"{p}.is_worn_any", "expr": f"{ep}.bag_idx >= 0 && {ep}.item_id != 27 && {ep}.item_id != 28 && {ep}.used_endurance > 0 ? 1 : 0"},
                {
                    "name": f"{p}.pct",
                    "expr": (
                        f"{ep}.bag_idx < 0 ? 0 : "
                        f"(({ep}.item_id == 27 || {ep}.item_id == 28 || {ep}.used_endurance <= 0) ? 100 : "
                        f"clamp(100 - {ep}.used_endurance * 10 - {ep}.used_break_rate * 5, 10, 100))"
                    ),
                },
                {"name": f"{p}.green", "expr": f"{p}.active && {p}.pct >= 70 ? 1 : 0"},
                {"name": f"{p}.amber", "expr": f"{p}.active && {p}.pct >= 35 && {p}.pct < 70 ? 1 : 0"},
                {"name": f"{p}.red", "expr": f"{p}.active && {p}.pct < 35 ? 1 : 0"},
            ])

    for i in range(6):
        ep = f"equip.amulet{i}"
        d.extend([
            {"name": f"amulet{i}.active", "expr": f"{ep}.bag_idx >= 0 ? 1 : 0"},
            {"name": f"amulet{i}.known_id", "expr": f"{ep}.bag_idx >= 0 && {ep}.item_id >= 61 && {ep}.item_id <= 80 ? 1 : 0"},
            {"name": f"amulet{i}.unknown_id", "expr": f"{ep}.bag_idx >= 0 && ({ep}.item_id < 61 || {ep}.item_id > 80) ? 1 : 0"},
        ])

    # Progress tab dynamic slot gates (0..11)
    for s in range(12):
        vis = f"mod.prog.slot.{s}.visible"
        d.append({"name": f"prog_slot_{s}_plain", "expr": f"({vis} && !mod.prog.slot.{s}.is_all && !mod.prog.slot.{s}.is_here) ? 1 : 0"})
        d.append({"name": f"prog_slot_{s}_all", "expr": f"({vis} && mod.prog.slot.{s}.is_all) ? 1 : 0"})
        d.append({"name": f"prog_slot_{s}_here", "expr": f"({vis} && !mod.prog.slot.{s}.is_all && mod.prog.slot.{s}.is_here) ? 1 : 0"})
        for cat in ("toads", "holes", "blocks", "treasures"):
            d.append({"name": f"prog_slot_{s}_{cat}_on", "expr": f"({vis} && mod.prog.slot.{s}.{cat}_max > 0) ? 1 : 0"})
            d.append({"name": f"prog_slot_{s}_{cat}_off", "expr": f"({vis} && mod.prog.slot.{s}.{cat}_max <= 0) ? 1 : 0"})

    d.append({"name": "mod_map_locked", "expr": "(mod.ready && !mod.map.unlocked) ? 1 : 0"})
    for mode_tag, mode_cond, max_g in (
        ("m1", "mod.btl.group_count == 1", 1),
        ("m2", "mod.btl.group_count == 2", 2),
        ("m3", "mod.btl.group_count >= 3", 6),
    ):
        for g in range(max_g):
            gvis = f"({mode_cond} && mod.btl.group.{g}.visible)"
            d.append({"name": f"btl_{mode_tag}_g{g}_vis", "expr": f"{gvis} ? 1 : 0"})
            for tk in range(4):
                d.append({"name": f"btl_{mode_tag}_g{g}_t{tk}", "expr": f"({gvis} && mod.btl.group.{g}.trait_kind == {tk}) ? 1 : 0"})
            for col_tag, col_cond, max_u in (
                ("c1", f"mod.btl.group.{g}.unit_count <= 6", 6),
                ("c2", f"mod.btl.group.{g}.unit_count >= 7", 12),
            ):
                for r in range(max_u):
                    uvis = f"({gvis} && {col_cond} && mod.btl.group.{g}.unit.{r}.visible)"
                    utgt = f"mod.btl.group.{g}.unit.{r}.targeted"
                    d.append({"name": f"btl_{mode_tag}_g{g}_{col_tag}_u{r}_vis", "expr": f"{uvis} ? 1 : 0"})
                    d.append({"name": f"btl_{mode_tag}_g{g}_{col_tag}_u{r}_vis_n", "expr": f"({uvis} && !{utgt}) ? 1 : 0"})
                    d.append({"name": f"btl_{mode_tag}_g{g}_{col_tag}_u{r}_vis_t", "expr": f"({uvis} && {utgt}) ? 1 : 0"})
                    for tier in range(3):
                        d.append({"name": f"btl_{mode_tag}_g{g}_{col_tag}_u{r}_tier{tier}", "expr": f"({uvis} && mod.btl.group.{g}.unit.{r}.hp_tier == {tier}) ? 1 : 0"})
                    for seg_n in (4, 6, 8, 10, 12):
                        d.append({"name": f"btl_{mode_tag}_g{g}_{col_tag}_u{r}_seg{seg_n}", "expr": f"({uvis} && mod.btl.group.{g}.unit.{r}.max_hp == {seg_n}) ? 1 : 0"})

    d.append({"name": "btl_lineup_on", "expr": "(mod.in_battle && mod.btl.lineup_active) ? 1 : 0"})
    d.append({"name": "btl_lineup_off", "expr": "(mod.in_battle && !mod.btl.lineup_active) ? 1 : 0"})
    d.append({"name": "btl_p0", "expr": "(mod.in_battle && mod.btl.partner_count <= 0) ? 1 : 0"})
    d.append({"name": "btl_p1", "expr": "(mod.in_battle && mod.btl.partner_count == 1) ? 1 : 0"})
    d.append({"name": "btl_p2", "expr": "(mod.in_battle && mod.btl.partner_count >= 2) ? 1 : 0"})
    d.append({"name": "btl_solo", "expr": "(mod.in_battle && !mod.btl.has_partner) ? 1 : 0"})
    d.append({"name": "btl_with_partner", "expr": "(mod.in_battle && mod.btl.has_partner) ? 1 : 0"})
    d.append({"name": "map_follow_on", "expr": "(mod.map.unlocked && mod.map.follow) ? 1 : 0"})
    d.append({"name": "map_follow_off", "expr": "(mod.map.unlocked && !mod.map.follow) ? 1 : 0"})
    for cat in ("toads", "holes", "blocks", "treasures"):
        d.append({"name": f"map_sel_{cat}_on", "expr": f"(mod.map.sel.visible && mod.map.sel.{cat}_max > 0) ? 1 : 0"})
        d.append({"name": f"map_sel_{cat}_off", "expr": f"(mod.map.sel.visible && mod.map.sel.{cat}_max <= 0) ? 1 : 0"})
    d.append({"name": "mod_party_0", "expr": "mod.party.count <= 0 ? 1 : 0"})
    d.append({"name": "mod_party_1", "expr": "mod.party.count == 1 ? 1 : 0"})
    d.append({"name": "mod_party_2", "expr": "mod.party.count == 2 ? 1 : 0"})
    d.append({"name": "mod_party_3", "expr": "mod.party.count >= 3 ? 1 : 0"})
    for opt_key in ("show_unvisited", "spoiler_safe", "show_dmg", "standby_cutscenes"):
        d.append({"name": f"settings_{opt_key}_on", "expr": f"(@flag:settings_open && @flag:settings_tab == 0 && mod.opt.{opt_key}) ? 1 : 0"})
        d.append({"name": f"settings_{opt_key}_off", "expr": f"(@flag:settings_open && @flag:settings_tab == 0 && !mod.opt.{opt_key}) ? 1 : 0"})
    d.append({"name": "settings_tab_0", "expr": "(@flag:settings_open && @flag:settings_tab == 0) ? 1 : 0"})
    d.append({"name": "settings_tab_1", "expr": "(@flag:settings_open && @flag:settings_tab == 1) ? 1 : 0"})
    for s_idx in range(4):
        d.append({"name": f"cheat_speed_{s_idx}_on", "expr": f"(@flag:settings_open && @flag:settings_tab == 1 && mod.cheat.speed == {s_idx}) ? 1 : 0"})
        d.append({"name": f"cheat_speed_{s_idx}_off", "expr": f"(@flag:settings_open && @flag:settings_tab == 1 && mod.cheat.speed != {s_idx}) ? 1 : 0"})
    for c_key, c_bind in (("star", "star"), ("inf_hp", "inf_hp"), ("inf_confetti", "inf_confetti"),
                          ("weak", "weak_enemies"), ("actions5", "actions5"), ("durability", "inf_durability")):
        d.append({"name": f"cheat_{c_key}_on", "expr": f"(@flag:settings_open && @flag:settings_tab == 1 && mod.cheat.{c_bind}) ? 1 : 0"})
        d.append({"name": f"cheat_{c_key}_off", "expr": f"(@flag:settings_open && @flag:settings_tab == 1 && !mod.cheat.{c_bind}) ? 1 : 0"})
    d.append({"name": "cheat_hp_changed", "expr": "(@flag:settings_open && @flag:settings_tab == 1 && mod.cheat.hp_changed) ? 1 : 0"})
    d.append({"name": "cheat_hp_unchanged", "expr": "(@flag:settings_open && @flag:settings_tab == 1 && !mod.cheat.hp_changed) ? 1 : 0"})
    for hp_val in (50, 150, 300, 500):
        d.append({"name": f"cheat_hp_eq_{hp_val}_on", "expr": f"(@flag:settings_open && @flag:settings_tab == 1 && mod.cheat.cur_hp_max == {hp_val}) ? 1 : 0"})
        d.append({"name": f"cheat_hp_eq_{hp_val}_off", "expr": f"(@flag:settings_open && @flag:settings_tab == 1 && mod.cheat.cur_hp_max != {hp_val}) ? 1 : 0"})

    equip_prefixes = (
        [f"hammer{i}" for i in range(4)]
        + [f"boots{i}" for i in range(4)]
        + [f"amulet{i}" for i in range(6)]
    )
    for ep in equip_prefixes:
        d.append({"name": f"mod_gear_{ep}_icon_on", "expr": f"({ep}.active && mod.equip.{ep}.has_icon) ? 1 : 0"})
        d.append({"name": f"mod_gear_{ep}_name_on", "expr": f"({ep}.active && mod.equip.{ep}.has_name) ? 1 : 0"})
        d.append({"name": f"mod_gear_{ep}_name_fb", "expr": f"({ep}.known_id && !mod.equip.{ep}.has_name) ? 1 : 0"})
        d.append({"name": f"mod_gear_{ep}_name_unk", "expr": f"({ep}.unknown_id && !mod.equip.{ep}.has_name) ? 1 : 0"})

    for wp in [f"hammer{i}" for i in range(4)] + [f"boots{i}" for i in range(4)]:
        d.append({"name": f"mod_gear_{wp}_hits_inf", "expr": f"({wp}.active && mod.equip.{wp}.is_inf) ? 1 : 0"})
        d.append({"name": f"mod_gear_{wp}_hits_risk", "expr": f"({wp}.active && !mod.equip.{wp}.is_inf && mod.equip.{wp}.at_risk) ? 1 : 0"})
        d.append({"name": f"mod_gear_{wp}_hits_norm", "expr": f"({wp}.active && !mod.equip.{wp}.is_inf && !mod.equip.{wp}.at_risk) ? 1 : 0"})

    return d


def build_ascii_table() -> list[str]:
    tbl = [""] * 128
    for c in range(32, 127):
        tbl[c] = chr(c)
    return tbl


def main() -> int:
    actions: dict[str, Any] = {
        "goto_field": {"kind": "page", "page": "field", "transition": "fade", "duration_ms": 140, "easing": "ease_out"},
        "goto_gear": {"kind": "page", "page": "gear", "transition": "fade", "duration_ms": 140, "easing": "ease_out"},
        "goto_map": {"kind": "page", "page": "map", "transition": "fade", "duration_ms": 140, "easing": "ease_out"},
        "goto_progress": {"kind": "page", "page": "progress", "transition": "fade", "duration_ms": 140, "easing": "ease_out"},
        "map_show_region": {"kind": "module", "action": "map_select_region", "argument": 0},
        "map_zoom_in": {"kind": "module", "action": "map_zoom_in", "argument": 0},
        "map_zoom_out": {"kind": "module", "action": "map_zoom_out", "argument": 0},
        "map_toggle_follow": {"kind": "module", "action": "map_toggle_follow", "argument": 0},
        "press_hint": {"kind": "button", "button": "X", "frames": 6},
        "press_menu": {"kind": "button", "button": "Plus", "frames": 6},
        "open_settings": {"kind": "flag", "flag": "settings_open", "value": 1},
        "close_settings": {"kind": "flag", "flag": "settings_open", "value": 0},
        "open_settings_tab": {"kind": "flag", "flag": "settings_tab", "value": 0},
        "open_cheats_tab": {"kind": "flag", "flag": "settings_tab", "value": 1},
        "toggle_unvisited": {"kind": "module", "action": "toggle_unvisited", "argument": 0},
        "toggle_spoiler": {"kind": "module", "action": "toggle_spoiler", "argument": 0},
        "toggle_dmg": {"kind": "module", "action": "toggle_dmg", "argument": 0},
        "toggle_cutscene": {"kind": "module", "action": "toggle_cutscene", "argument": 0},
        "cheat_speed_0": {"kind": "module", "action": "cheat_speed", "argument": 0},
        "cheat_speed_1": {"kind": "module", "action": "cheat_speed", "argument": 1},
        "cheat_speed_2": {"kind": "module", "action": "cheat_speed", "argument": 2},
        "cheat_speed_3": {"kind": "module", "action": "cheat_speed", "argument": 3},
        "cheat_toggle_star": {"kind": "module", "action": "cheat_toggle_star", "argument": 0},
        "cheat_toggle_inf_hp": {"kind": "module", "action": "cheat_toggle_inf_hp", "argument": 0},
        "cheat_toggle_inf_confetti": {"kind": "module", "action": "cheat_toggle_inf_confetti", "argument": 0},
        "cheat_hp_minus5": {"kind": "module", "action": "cheat_hp_delta", "argument": -5},
        "cheat_hp_plus5": {"kind": "module", "action": "cheat_hp_delta", "argument": 5},
        "cheat_hp_50": {"kind": "module", "action": "cheat_hp_set", "argument": 50},
        "cheat_hp_150": {"kind": "module", "action": "cheat_hp_set", "argument": 150},
        "cheat_hp_300": {"kind": "module", "action": "cheat_hp_set", "argument": 300},
        "cheat_hp_500": {"kind": "module", "action": "cheat_hp_set", "argument": 500},
        "cheat_hp_restore": {"kind": "module", "action": "cheat_hp_restore", "argument": 0},
        "cheat_toggle_weak": {"kind": "module", "action": "cheat_toggle_weak", "argument": 0},
        "cheat_toggle_actions5": {"kind": "module", "action": "cheat_toggle_actions5", "argument": 0},
        "cheat_toggle_durability": {"kind": "module", "action": "cheat_toggle_durability", "argument": 0},
        "cheat_reset_all": {"kind": "module", "action": "cheat_reset_all", "argument": 0},
    }
    for k in range(1, 7):
        actions[f"map_jump_w{k}"] = {"kind": "module", "action": "map_select_region", "argument": k}
        actions[f"prog_show_w{k}"] = {"kind": "module", "action": "prog_select_region", "argument": k}
    for p in range(11):
        actions[f"map_tap_pin_{p}"] = {"kind": "module", "action": "map_select_pin", "argument": p}

    manifest: dict[str, Any] = {
        "format": 1,
        "title_id": "0100A3900C3E2000",
        "name": "OrigamiKing",
        "min_runtime": 18,
        "canvas_w": 1240,
        "canvas_h": 1080,
        "background": BG_CANVAS,
        "font": "file:ui/nunito_bold.mfnt",
        "font_atlas": "file:ui/nunito_bold.png",
        "anim_hz": 60,
        "flags": {
            "map_view": 0,
            "prog_view": 0,
            "settings_open": 0,
            "settings_tab": 0,
        },
        "page_binds": [
            {
                "point": "mod.in_game",
                "equals": 0,
                "ready_bind": "mod.ready",
                "when_equal": {"page": "standby", "transition": "fade", "duration_ms": 180},
                "when_not_equal": {"page": "field", "transition": "fade", "duration_ms": 180},
            },
        ],
        "haptics": {
            "enabled": True,
            "respect_system": True,
            "tap": "click",
            "select": "light",
            "refused": "off",
        },
        "nav": {
            "enabled": True,
            "color": COINS_GOLD,
            "frame": 4,
            "haptic": "light",
        },
        "tables": {
            "ascii": build_ascii_table(),
        },
        "derived": build_derived(),
        "actions": actions,
        "pages": [
            build_standby_page(),
            build_field_page(),
            build_gear_page(),
            build_map_page(),
            build_progress_page(),
        ],
    }

    pkg_json_path = REPO_ROOT / "package" / "package.json"
    if pkg_json_path.is_file():
        pkg_meta = json.loads(pkg_json_path.read_text(encoding="utf-8"))
        if "requires_module" in pkg_meta:
            manifest["requires_module"] = pkg_meta["requires_module"]
        if "module" in pkg_meta:
            manifest["module"] = pkg_meta["module"]

    MANIFEST_PATH.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(
        f"[manifest] Wrote {MANIFEST_PATH} ({MANIFEST_PATH.stat().st_size} B, "
        f"{len(manifest['derived'])} derived, "
        f"{[(p['id'], len(p['widgets'])) for p in manifest['pages']]})"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
