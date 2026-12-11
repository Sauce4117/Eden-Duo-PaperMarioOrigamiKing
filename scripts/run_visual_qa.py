#!/usr/bin/env python3
"""Headless Visual QA runner for OrigamiKing v0.1.0 companion package.

Syncs package/ into local/eden/user/load/0100A3900C3E2000/OrigamiKing-0.1.0/,
boots local/eden/eden-cli.exe headlessly with --aux-virtual --null-render
and EDEN_DSMOD_NO_GUEST_BRIDGE=1, verifies live DSMod runtime values, and captures:
  save_a (7 views):
    - field        (Page 0)
    - gear         (Page 1)
    - map_region   (Page 2, default W6 Final Area)
    - map_world    (Page 2, World overview via World switcher)
    - map_w4_sea   (Page 2, Purple Streamer Great Sea chart via World node tap)
    - progress_w6  (Page 3, default Final Streamer)
    - progress_w1  (Page 3, Red Streamer via Streamer selector tap)
  save_b (2 views):
    - field        (Page 0)
    - gear         (Page 1)
"""

from __future__ import annotations

import json
import shutil
import sys
import time
from pathlib import Path

from run_memory_scan import (
    REPO_ROOT,
    TITLE_ID,
    USER_DIR,
    EdenSession,
    load_save_profile,
    swap_save,
)

PACKAGE_SRC = REPO_ROOT / "package"
MOD_INSTALL_DIR = USER_DIR / "load" / TITLE_ID / "OrigamiKing-0.1.0"
QA_CAPTURES_DIR = REPO_ROOT / "local" / "captures"
QA_MODULE_DIR = REPO_ROOT / "local" / "qa_module"
QA_WIN_DLL = QA_MODULE_DIR / "windows-x86_64" / f"{TITLE_ID}.dll"
QA_WIN_META = QA_MODULE_DIR / "windows-x86_64.json"

# Center coordinates of navigation & interactive targets on the 1240x1080 canvas
FIELD_TAB_XY = (171, 1001)
GEAR_TAB_XY = (470, 1001)
MAP_TAB_XY = (769, 1001)
PROGRESS_TAB_XY = (1068, 1001)

MAP_REGION_BTN_XY = (960, 196)
MAP_WORLD_BTN_XY = (1104, 196)
MAP_WORLD_PURPLE_NODE_XY = (994, 666)
PROG_RED_PILL_XY = (125, 350)
PROG_YELLOW_PILL_XY = (521, 350)
PROG_PURPLE_PILL_XY = (719, 350)


def clear_stale_qa_captures(saves: list[str]) -> None:
    """Remove stale qa_*.png captures before generating fresh ones."""
    if not QA_CAPTURES_DIR.exists():
        return
    removed = 0
    if set(saves) >= {"save_a", "save_b"}:
        patterns = ["qa_*.png"]
    else:
        patterns = [f"qa_{s}_*.png" for s in saves] + [f"qa_{s}-*.png" for s in saves]
    for pat in patterns:
        for p in QA_CAPTURES_DIR.glob(pat):
            try:
                p.unlink()
                removed += 1
            except OSError:
                pass
    if removed:
        print(f"[clean] Removed {removed} stale QA capture(s) from {QA_CAPTURES_DIR}", flush=True)


def sync_package() -> Path:
    """Copy package/ into local/eden/user/load/<TITLE_ID>/OrigamiKing-0.1.0/ and stage local QA DLL if present."""
    MOD_INSTALL_DIR.mkdir(parents=True, exist_ok=True)
    shutil.copytree(PACKAGE_SRC, MOD_INSTALL_DIR, dirs_exist_ok=True)

    if QA_WIN_DLL.is_file() and QA_WIN_META.is_file():
        win_meta = json.loads(QA_WIN_META.read_text(encoding="utf-8"))
        dst_dll = MOD_INSTALL_DIR / "dualscreen" / "modules" / "windows-x86_64" / f"{TITLE_ID}.dll"
        dst_dll.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(QA_WIN_DLL, dst_dll)

        man_path = MOD_INSTALL_DIR / "dualscreen" / "manifest.json"
        man = json.loads(man_path.read_text(encoding="utf-8"))
        if isinstance(man.get("module"), dict):
            man["module"].setdefault("libraries", {})["windows-x86_64"] = win_meta
            man_path.write_text(json.dumps(man, indent=2) + "\n", encoding="utf-8")
            print(f"[sync] Staged local QA DLL -> {dst_dll}", flush=True)

    print(f"[sync] Installed companion package -> {MOD_INSTALL_DIR}", flush=True)
    return MOD_INSTALL_DIR


def capture_screen2(sess: EdenSession, dest_png: Path, timeout: float = 10.0) -> Path:
    """Trigger <prefix>.shot and copy the freshly written <prefix>-screen2.png to dest_png."""
    shot_trigger = Path(f"{sess.prefix}.shot")
    raw_png = Path(f"{sess.prefix}-screen2.png")
    if raw_png.exists():
        raw_png.unlink()

    shot_trigger.write_text("", encoding="utf-8")
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if not shot_trigger.exists() and raw_png.is_file() and raw_png.stat().st_size > 0:
            time.sleep(0.15)
            dest_png.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(raw_png, dest_png)
            print(f"[shot] Saved {dest_png} ({dest_png.stat().st_size} bytes)", flush=True)
            return dest_png
        time.sleep(0.05)
    raise TimeoutError(f"Timed out waiting for {raw_png} (trigger exists={shot_trigger.exists()})")


def tap_and_wait_page(sess: EdenSession, xy: tuple[int, int], target_page: int, label: str) -> bool:
    """Tap a UI button and wait for animinfo to settle on target_page."""
    tap_out = sess.send_cmd(
        f"tap {xy[0]} {xy[1]}",
        expect_substr="DSMod tap queued",
        timeout=10.0,
        settle_s=0.1,
    )
    for ln in tap_out:
        print("  ", ln, flush=True)

    deadline = time.monotonic() + 8.0
    while time.monotonic() < deadline:
        time.sleep(0.35)
        anim = sess.send_cmd("animinfo", expect_substr="DSMod animinfo", timeout=5.0, settle_s=0.05)
        for ln in anim:
            if f"page {target_page} " in ln and "transition idle" in ln:
                print("  ", ln, flush=True)
                time.sleep(0.35)
                return True
    print(f"  [WARN] Did not observe 'page {target_page} transition idle' after {label} tap!", flush=True)
    return False


def tap_and_wait_value(
    sess: EdenSession,
    xy: tuple[int, int],
    query_vars: str,
    expect_token: str,
    label: str,
) -> bool:
    """Tap a flag-driven control and wait until `value <query_vars>` contains expect_token."""
    tap_out = sess.send_cmd(
        f"tap {xy[0]} {xy[1]}",
        expect_substr="DSMod tap queued",
        timeout=10.0,
        settle_s=0.1,
    )
    for ln in tap_out:
        print("  ", ln, flush=True)

    deadline = time.monotonic() + 8.0
    last_lines: list[str] = []
    while time.monotonic() < deadline:
        time.sleep(0.35)
        last_lines = sess.send_cmd(
            f"value {query_vars}",
            expect_substr="DSMod value",
            timeout=5.0,
            settle_s=0.05,
        )
        if any(expect_token in ln for ln in last_lines):
            for ln in last_lines:
                print("  ", ln, flush=True)
            time.sleep(0.35)
            return True
    for ln in last_lines:
        print("  ", ln, flush=True)
    print(f"  [WARN] Did not observe '{expect_token}' after {label} tap!", flush=True)
    return False


def check_dsmod_logs(sess: EdenSession) -> list[str]:
    """Extract all DSMod log lines from this session's stdout log."""
    if not sess.stdout_path.is_file():
        return []
    text = sess.stdout_path.read_text(encoding="utf-8", errors="replace")
    return [ln for ln in text.splitlines() if "DSMod" in ln or "dsmod" in ln.lower()]


def run_qa_for_save(save_name: str, timeout: float = 90.0) -> bool:
    profile = load_save_profile(save_name)
    dst = swap_save(save_name)
    print(f"\n================ Visual QA: {save_name} ({dst}) ================", flush=True)

    sess = EdenSession(f"qa_{save_name}")
    sess.prefix = QA_CAPTURES_DIR / f"qa_{save_name}"
    QA_CAPTURES_DIR.mkdir(parents=True, exist_ok=True)

    ok = True
    with sess:
        sess.advance_to_gameplay(profile, max_wait_s=timeout)
        time.sleep(0.8)

        val_lines_1 = sess.send_cmd(
            "value hp hp_max coins confetti confetti_max toads.total_rescued "
            "mod.ready mod.toads_total mod.global.toads mod.global.holes mod.global.blocks mod.global.treasures "
            "mod.r.w1.toads_pct mod.r.w1.holes_pct mod.r.w1.blocks_pct mod.r.w1.treasures_pct "
            "record.total_coins record.shop_coins equip.amulet_count "
            "area.world area.world_u16 area.map_id4 map.cur_world map.show_w6 zone.w6c2",
            expect_substr="DSMod value",
            timeout=10.0,
            settle_s=0.2,
        )
        for ln in val_lines_1:
            print("  ", ln, flush=True)

        val_lines_2 = sess.send_cmd(
            "value equip.hammer0.item_id hammer0.pct equip.hammer1.item_id hammer1.pct "
            "equip.boots0.item_id boots0.pct equip.boots1.item_id boots1.pct "
            "equip.amulet0.item_id equip.amulet1.item_id equip.amulet2.bag_idx "
            "mod.equip.hammer0.name mod.equip.hammer0.icon mod.equip.amulet0.name mod.equip.amulet0.icon",
            expect_substr="DSMod value",
            timeout=10.0,
            settle_s=0.2,
        )
        for ln in val_lines_2:
            print("  ", ln, flush=True)

        # Page 0: Field
        capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_field-screen2.png")

        # Settings Overlay (open -> capture -> close)
        if tap_and_wait_value(
            sess,
            (1158, 72),
            "@flag:settings_open mod.opt.show_unvisited mod.opt.spoiler_safe mod.opt.show_dmg mod.opt.standby_cutscenes",
            "@flag:settings_open=1",
            "Settings gear",
        ):
            capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_settings-screen2.png")
            if tap_and_wait_value(
                sess,
                (458, 140),
                "@flag:settings_tab mod.cheat.cur_hp_max mod.cheat.hp_header mod.cheat.restore_label mod.cheat.active_text",
                "@flag:settings_tab=1",
                "Cheats tab",
            ):
                capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_cheats-screen2.png")
                tap_and_wait_value(
                    sess,
                    (266, 140),
                    "@flag:settings_tab",
                    "@flag:settings_tab=0",
                    "Settings tab",
                )
            tap_and_wait_value(
                sess,
                (1038, 140),
                "@flag:settings_open",
                "@flag:settings_open=0",
                "Settings Close",
            )
        else:
            ok = False

        # Page 2: Gear
        if not tap_and_wait_page(sess, GEAR_TAB_XY, 2, "Gear tab"):
            ok = False
        capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_gear-screen2.png")

        if save_name == "save_a":
            # Page 3: Map (default Region = W6 Final Area with live Mario marker)
            if not tap_and_wait_page(sess, MAP_TAB_XY, 3, "Map tab"):
                ok = False
            map_chk = sess.send_cmd(
                "value mod.map.unlocked mod.map.cur_region mod.map.active_region "
                "mod.map.is_pinned mod.map.marker_visible mod.map.sel.visible mod.map.sel.name mod.map.bg_icon",
                expect_substr="DSMod value",
                timeout=10.0,
                settle_s=0.5,
            )
            for ln in map_chk:
                print("  ", ln, flush=True)
            capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_map-screen2.png")

            # Preview W1..W5 via Left Vertical Region Selector Tabs (x = 138, y = 116 + idx*136 + 61)
            for sid, label in ((1, "Red"), (2, "Blue"), (3, "Yellow"), (4, "Purple"), (5, "Green")):
                pill_xy = (138, 116 + (sid - 1) * 136 + 61)
                if not tap_and_wait_value(
                    sess,
                    pill_xy,
                    "mod.map.active_region mod.map.sel.name mod.map.sel.toads mod.map.sel.toads_max",
                    f"mod.map.active_region={sid}",
                    f"Map tab {label}",
                ):
                    ok = False
                if sid == 1:
                    # Tap Toad Town pin (Pos_G1 at ~(0.321, 0.532) -> (564, 500)) to verify pin selection
                    tap_and_wait_value(
                        sess,
                        (564, 500),
                        "mod.map.sel.name mod.map.sel.toads mod.map.sel.holes mod.map.sel.blocks mod.map.sel.treasures",
                        'mod.map.sel.name="Toad Town"',
                        "Red Streamer Toad Town pin",
                    )
                    if tap_and_wait_value(
                        sess,
                        (1129, 159),
                        "mod.map.follow mod.map.bg_icon",
                        "mod.map.follow=1",
                        "Map Follow Zoom",
                    ):
                        capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_map_w1_zoom-screen2.png")
                        tap_and_wait_value(
                            sess,
                            (1129, 159),
                            "mod.map.follow mod.map.bg_icon",
                            "mod.map.follow=0",
                            "Map Fit Reset",
                        )
                time.sleep(0.4)
                capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_map_w{sid}-screen2.png")

            # Return to live current region via Final tab (138, 174 + 5*126 + 54 = 858)
            if not tap_and_wait_value(
                sess,
                (138, 858),
                "mod.map.active_region mod.map.is_pinned mod.map.marker_visible",
                "mod.map.active_region=6",
                "Map tab Final",
            ):
                ok = False

            # Page 3: Progress (default Final Streamer = W6)
            if not tap_and_wait_page(sess, PROGRESS_TAB_XY, 4, "Progress tab"):
                ok = False
            prog_chk = sess.send_cmd(
                "value mod.prog.active_region mod.prog.zone_count prog_tab_6_on "
                "@scroll:prog_zones @scroll_max:prog_zones @scroll_count:prog_zones",
                expect_substr="DSMod value",
                timeout=10.0,
                settle_s=0.1,
            )
            for ln in prog_chk:
                print("  ", ln, flush=True)
            capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_progress_w6-screen2.png")

            # Page 3: Progress -> Red Streamer via Streamer selector pill
            if not tap_and_wait_value(
                sess,
                PROG_RED_PILL_XY,
                "mod.prog.active_region mod.prog.zone_count prog_tab_1_on @scroll:prog_zones @scroll_max:prog_zones",
                "prog_tab_1_on=1",
                "Red Streamer pill",
            ):
                ok = False
            capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_progress_w1-screen2.png")

            # Page 3: Progress -> Yellow Streamer (longest zone list: 11 zones)
            if not tap_and_wait_value(
                sess,
                PROG_YELLOW_PILL_XY,
                "mod.prog.active_region mod.prog.zone_count prog_tab_3_on @scroll:prog_zones @scroll_max:prog_zones",
                "prog_tab_3_on=1",
                "Yellow Streamer pill",
            ):
                ok = False
            capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_progress_w3-screen2.png")

            # Page 3: Progress -> Purple Streamer via Streamer selector pill
            if not tap_and_wait_value(
                sess,
                PROG_PURPLE_PILL_XY,
                "mod.prog.active_region mod.prog.zone_count prog_tab_4_on @scroll:prog_zones @scroll_max:prog_zones",
                "prog_tab_4_on=1",
                "Purple Streamer pill",
            ):
                ok = False
            capture_screen2(sess, QA_CAPTURES_DIR / f"qa_{save_name}_progress_w4-screen2.png")

        # Clean up raw intermediate <prefix>-screen2.png / -screen1.png trigger outputs
        for suffix in ("-screen1.png", "-screen2.png"):
            raw = Path(f"{sess.prefix}{suffix}")
            if raw.exists():
                try:
                    raw.unlink()
                except OSError:
                    pass

        dsmod_lines = check_dsmod_logs(sess)
        print("[logs] DSMod runtime lines:", flush=True)
        for ln in dsmod_lines[:60]:
            print("  ", ln, flush=True)
            if "<Error>" in ln or "<Warning>" in ln:
                ok = False
        # Also verify no Error/Warning lines appeared later in the log
        for ln in dsmod_lines[60:]:
            if "<Error>" in ln or "<Warning>" in ln:
                print("  [LATE WARN/ERR]", ln, flush=True)
                ok = False

    return ok


def main() -> int:
    sync_package()
    saves = sys.argv[1:] if len(sys.argv) > 1 else ["save_a", "save_b"]
    clear_stale_qa_captures(saves)
    all_ok = True
    for save_name in saves:
        if not run_qa_for_save(save_name):
            all_ok = False
    print(f"\n=== Visual QA Capture Finished (logs_clean={all_ok}) ===", flush=True)
    return 0 if all_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
