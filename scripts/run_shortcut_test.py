#!/usr/bin/env python3
"""Live Screen 1 + Screen 2 shortcut verification test on save_a.

Launches local/eden/eden-cli.exe with --aux-virtual and EDEN_DSMOD_NO_GUEST_BRIDGE=1
(WITHOUT --null-render or SDL_VIDEODRIVER=dummy) so Screen 1 renders the live game.
Tests synthetic touch taps on Screen 2's Hint (X) and Menu (+) buttons and captures
both screen1 and screen2 PNGs at baseline, after Hint (X), and after Menu (+).
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

from run_memory_scan import (
    BASE_NSP,
    CAPTURES_DIR,
    EDEN_CLI,
    REPO_ROOT,
    USER_DIR,
    EdenSession,
    load_save_profile,
    swap_save,
)
from run_visual_qa import sync_package

QA_CAPTURES_DIR = REPO_ROOT / "local" / "captures"

# Center coordinates of Hint (X) and Menu (+) buttons on the 1240x1080 Screen 2 canvas
HINT_BTN_XY = (770, 1001)
MENU_BTN_XY = (1068, 1001)


class LiveRenderSession(EdenSession):
    """EdenSession subclass that renders Screen 1 live (no --null-render, no dummy SDL)."""

    def start(self) -> None:
        ini_path = USER_DIR / "config" / "sdl2-config.ini"
        if ini_path.is_file():
            txt = ini_path.read_text(encoding="utf-8", errors="replace")
            updated = txt.replace("use_gdbstub=true", "use_gdbstub=false")
            updated = updated.replace("\nbackend=2\n", "\nbackend=1\n")
            updated = updated.replace("\nbackend=2\r\n", "\nbackend=1\r\n")
            if updated != txt:
                ini_path.write_text(updated, encoding="utf-8")

        for f in (self.cmd_file, self.cmd_out, Path(f"{self.prefix}.btn"), Path(f"{self.prefix}.shot")):
            if f.exists():
                f.unlink()

        env = os.environ.copy()
        env["EDEN_DSMOD_NO_GUEST_BRIDGE"] = "1"
        env["EDEN_VSYNC"] = "0"
        env.pop("SDL_VIDEODRIVER", None)
        env["EDEN_DSMOD_CMD"] = str(self.cmd_file)
        env.update(self.extra_env)

        args = [
            str(EDEN_CLI),
            "--aux-virtual",
            "--screenshot-prefix",
            str(self.prefix),
            "--filter",
            "*:Info",
            "-g",
            str(BASE_NSP),
        ]

        self._stdout_fh = open(self.stdout_path, "wb")
        self._stderr_fh = open(self.stderr_path, "wb")
        self.proc = subprocess.Popen(
            args,
            cwd=str(REPO_ROOT),
            env=env,
            stdout=self._stdout_fh,
            stderr=self._stderr_fh,
        )
        self._log_offset = 0
        self._stdout_offset = 0
        self._out_offset = 0

        deadline = time.monotonic() + 45.0
        while time.monotonic() < deadline:
            if self.proc.poll() is not None:
                raise RuntimeError(f"eden-cli exited early with code {self.proc.returncode}")
            lines = self._read_new_log_lines()
            if any("DSMod: runtime started" in ln for ln in lines):
                return
            time.sleep(0.15)
        raise TimeoutError("Timed out waiting for DSMod runtime to start")


def capture_both(sess: EdenSession, stem: str, timeout: float = 15.0) -> tuple[Path, Path]:
    """Trigger <prefix>.shot and copy both -screen1.png and -screen2.png to local/captures/<stem>-screen{1,2}.png."""
    shot_trigger = Path(f"{sess.prefix}.shot")
    raw1 = Path(f"{sess.prefix}-screen1.png")
    raw2 = Path(f"{sess.prefix}-screen2.png")
    for p in (raw1, raw2):
        if p.exists():
            p.unlink()

    shot_trigger.write_text("", encoding="utf-8")
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if (
            not shot_trigger.exists()
            and raw1.is_file()
            and raw1.stat().st_size > 0
            and raw2.is_file()
            and raw2.stat().st_size > 0
        ):
            time.sleep(0.25)
            dst1 = QA_CAPTURES_DIR / f"{stem}-screen1.png"
            dst2 = QA_CAPTURES_DIR / f"{stem}-screen2.png"
            shutil.copyfile(raw1, dst1)
            shutil.copyfile(raw2, dst2)
            print(
                f"[shot] {stem}: screen1={dst1.stat().st_size} B, screen2={dst2.stat().st_size} B",
                flush=True,
            )
            return dst1, dst2
        time.sleep(0.05)
    raise TimeoutError(
        f"Timed out waiting for {stem} screenshots "
        f"(trigger={shot_trigger.exists()}, s1={raw1.exists()}, s2={raw2.exists()})"
    )


def main() -> int:
    sync_package()
    profile = load_save_profile("save_a")
    dst = swap_save("save_a")
    print(f"=== Shortcut Verification on save_a ({dst}) ===", flush=True)

    QA_CAPTURES_DIR.mkdir(parents=True, exist_ok=True)
    sess = LiveRenderSession("shortcut_live")
    sess.prefix = QA_CAPTURES_DIR / "shortcut_live"

    with sess:
        sess.advance_to_gameplay(profile, max_wait_s=90.0)
        # Wait for live 3D scene to finish fading in on Screen 1
        time.sleep(2.0)

        # 1. Baseline capture
        capture_both(sess, "shortcut_base")

        # 2. Tap "Hint (X)" on Screen 2
        print(f"[test] Tapping Hint (X) at {HINT_BTN_XY}...", flush=True)
        out_hint = sess.send_cmd(
            f"tap {HINT_BTN_XY[0]} {HINT_BTN_XY[1]}",
            expect_substr="DSMod tap queued",
            timeout=10.0,
            settle_s=0.1,
        )
        for ln in out_hint:
            print("  ", ln, flush=True)
        time.sleep(1.8)
        capture_both(sess, "shortcut_hint")

        # 3. Dismiss Olivia's hint dialog (press A/B several times with gaps)
        print("[test] Dismissing Olivia hint dialog...", flush=True)
        sess.send_btn_script([
            "A 150", "wait 700",
            "B 150", "wait 700",
            "A 150", "wait 700",
            "B 150", "wait 700",
            "B 150", "wait 900",
        ])
        sess.wait_btn_consumed(timeout=10.0)
        time.sleep(5.0)

        # 4. Tap "Menu (+)" on Screen 2
        print(f"[test] Tapping Menu (+) at {MENU_BTN_XY}...", flush=True)
        out_menu = sess.send_cmd(
            f"tap {MENU_BTN_XY[0]} {MENU_BTN_XY[1]}",
            expect_substr="DSMod tap queued",
            timeout=10.0,
            settle_s=0.1,
        )
        for ln in out_menu:
            print("  ", ln, flush=True)
        time.sleep(1.8)
        capture_both(sess, "shortcut_menu")

        # Check runtime responsiveness & logs
        val_out = sess.send_cmd("value hp coins area.world", expect_substr="DSMod value", timeout=10.0, settle_s=0.1)
        for ln in val_out:
            print("  ", ln, flush=True)

    # Print relevant DSMod action/tap/error log lines
    if sess.stdout_path.is_file():
        print("[logs] Relevant DSMod tap/action/warning/error lines:", flush=True)
        for ln in sess.stdout_path.read_text(encoding="utf-8", errors="replace").splitlines():
            if "DSMod" in ln and any(k in ln for k in ("tap (", "action", "press_", "<Warning>", "<Error>", "loaded 'OrigamiKing")):
                print("  ", ln, flush=True)

    print("=== Shortcut Verification Complete ===", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
