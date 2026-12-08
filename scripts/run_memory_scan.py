#!/usr/bin/env python3
"""Headless Eden Duo memory scanner & pointer-chain verifier for Paper Mario: The Origami King.

Drives local/eden/eden-cli.exe in headless mode (--aux-virtual, --null-render,
EDEN_DSMOD_NO_GUEST_BRIDGE=1, EDEN_DSMOD_CMD=...) against generated differential
saves (local/saves/generated/save_a and save_b).

Usage:
  python scripts/run_memory_scan.py boot-test save_a
  python scripts/run_memory_scan.py cmd save_a "cluster 13579 47 115 111" "findi 13579"
  python scripts/run_memory_scan.py scan
  python scripts/run_memory_scan.py verify --json package/e74395f066fd8ccb51ec17b39b3da2c8.json
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
from pathlib import Path
from typing import Any


REPO_ROOT = Path(__file__).resolve().parent.parent
EDEN_DIR = REPO_ROOT / "local" / "eden"
EDEN_CLI = EDEN_DIR / "eden-cli.exe"
USER_DIR = EDEN_DIR / "user"
EDEN_LOG = USER_DIR / "log" / "eden_log.txt"
PROFILES_DAT = USER_DIR / "nand" / "system" / "save" / "8000000000000010" / "su" / "avators" / "profiles.dat"
BASE_NSP = EDEN_DIR / "games" / "Paper Mario The Origami King [0100A3900C3E2000][v0][Base].nsp"
SAVES_ROOT = REPO_ROOT / "local" / "saves" / "generated"
CAPTURES_DIR = REPO_ROOT / "local" / "captures" / "scan"
TITLE_ID = "0100A3900C3E2000"


def load_save_profile(save_name: str) -> dict[str, Any]:
    """Read expected values directly from local/saves/generated/<save_name>/data00.bin."""
    data00 = SAVES_ROOT / save_name / "data00.bin"
    raw = data00.read_bytes()
    parsed = json.loads(raw[:-8].decode("utf-8"))
    pouch = parsed["Pouch"]
    eq = pouch["equipment"]
    bag = eq["bag"]

    def equip_slots(cat: str) -> list[dict[str, Any]]:
        out = []
        for idx in eq.get(cat, []):
            entry = bag.get(str(idx)) if idx >= 0 else None
            out.append({"bag_index": idx, **(entry or {})})
        return out

    return {
        "name": save_name,
        "hp": pouch["hp"],
        "hp_max": pouch["hp_max"],
        "coin": pouch["coin"],
        "confetti": pouch["confetti_paper"],
        "confetti_max": pouch["confetti_paper_max"],
        "world_name": pouch.get("world_name", ""),
        "course_name": pouch.get("course_name", ""),
        "map_name": pouch.get("map_name", ""),
        "header_map_name": parsed["Header"].get("mapName", ""),
        "boots": equip_slots("boots"),
        "hammer": equip_slots("hammer"),
        "amulet": equip_slots("amulet"),
        "raw": parsed,
    }


def resolve_user_uuid() -> str:
    """Resolve the portable profile UUID folder name matching Eden's SaveDataFactory."""
    save_root = USER_DIR / "nand" / "user" / "save" / "0000000000000000"
    if save_root.is_dir():
        for child in sorted(save_root.iterdir()):
            if child.is_dir() and len(child.name) == 32 and (child / TITLE_ID).is_dir():
                return child.name
    if PROFILES_DAT.is_file():
        data = PROFILES_DAT.read_bytes()
        if len(data) >= 0x20:
            u0, u1 = struct.unpack_from("<QQ", data, 0x10)
            if u0 != 0 or u1 != 0:
                return f"{u1:016X}{u0:016X}"
    raise RuntimeError(f"Could not determine Eden user UUID from {PROFILES_DAT}")


def swap_save(save_name: str) -> Path:
    """Copy cf.bin and data00.bin from local/saves/generated/<save_name>/ into NAND save dir."""
    src_dir = SAVES_ROOT / save_name
    for fname in ("cf.bin", "data00.bin"):
        if not (src_dir / fname).is_file():
            raise FileNotFoundError(f"Missing generated save file: {src_dir / fname}")

    uuid_hex = resolve_user_uuid()
    dst_dir = USER_DIR / "nand" / "user" / "save" / "0000000000000000" / uuid_hex / TITLE_ID
    dst_dir.mkdir(parents=True, exist_ok=True)

    # Clear stale extra save files so slot 0 is always clean
    for existing in list(dst_dir.iterdir()):
        if existing.is_file():
            existing.unlink()

    for fname in ("cf.bin", "data00.bin"):
        shutil.copyfile(src_dir / fname, dst_dir / fname)

    return dst_dir


class EdenSession:
    """Manages one headless eden-cli.exe process with .btn input and EDEN_DSMOD_CMD console."""

    def __init__(self, tag: str, extra_env: dict[str, str] | None = None) -> None:
        self.tag = tag
        CAPTURES_DIR.mkdir(parents=True, exist_ok=True)
        self.prefix = CAPTURES_DIR / f"{tag}"
        self.cmd_file = CAPTURES_DIR / f"{tag}_cmd.in"
        self.cmd_out = Path(f"{self.cmd_file}.out")
        self.stdout_path = CAPTURES_DIR / f"{tag}_stdout.log"
        self.stderr_path = CAPTURES_DIR / f"{tag}_stderr.log"
        self.extra_env = extra_env or {}
        self.proc: subprocess.Popen[bytes] | None = None
        self._log_offset = 0
        self._stdout_offset = 0
        self._out_offset = 0

    def start(self) -> None:
        # Ensure gdbstub is disabled in sdl2-config.ini so headless boot never suspends
        ini_path = USER_DIR / "config" / "sdl2-config.ini"
        self._saved_backend_line: str | None = None
        if ini_path.is_file():
            txt = ini_path.read_text(encoding="utf-8", errors="replace")
            for ln in txt.splitlines():
                if ln.startswith("backend="):
                    self._saved_backend_line = ln
                    break
            if "use_gdbstub=true" in txt:
                ini_path.write_text(txt.replace("use_gdbstub=true", "use_gdbstub=false"), encoding="utf-8")

        for f in (self.cmd_file, self.cmd_out, Path(f"{self.prefix}.btn"), Path(f"{self.prefix}.shot")):
            if f.exists():
                f.unlink()

        env = os.environ.copy()
        env["EDEN_DSMOD_NO_GUEST_BRIDGE"] = "1"
        env["EDEN_VSYNC"] = "0"
        env["SDL_VIDEODRIVER"] = "dummy"
        env["EDEN_DSMOD_CMD"] = str(self.cmd_file)
        env.update(self.extra_env)

        args = [
            str(EDEN_CLI),
            "--aux-virtual",
            "--null-render",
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

        # Wait until eden_log.txt is created and DSMod runtime has initialized
        deadline = time.monotonic() + 30.0
        while time.monotonic() < deadline:
            if self.proc.poll() is not None:
                raise RuntimeError(f"eden-cli exited early with code {self.proc.returncode}")
            lines = self._read_new_log_lines()
            if any("DSMod: runtime started" in ln for ln in lines):
                return
            time.sleep(0.15)
        raise TimeoutError("Timed out waiting for DSMod runtime to start")

    def stop(self) -> None:
        if self.proc is not None:
            if self.proc.poll() is None:
                self.proc.terminate()
                try:
                    self.proc.wait(timeout=5.0)
                except subprocess.TimeoutExpired:
                    self.proc.kill()
                    self.proc.wait(timeout=5.0)
            self.proc = None
        for attr in ("_stdout_fh", "_stderr_fh"):
            fh = getattr(self, attr, None)
            if fh is not None:
                fh.close()
                setattr(self, attr, None)
        if getattr(self, "_saved_backend_line", None) is not None:
            ini_path = USER_DIR / "config" / "sdl2-config.ini"
            if ini_path.is_file():
                txt = ini_path.read_text(encoding="utf-8", errors="replace")
                lines = [
                    self._saved_backend_line if ln.startswith("backend=") else ln
                    for ln in txt.splitlines()
                ]
                ini_path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    def __enter__(self) -> "EdenSession":
        self.start()
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.stop()

    def _read_new_log_lines(self) -> list[str]:
        lines: list[str] = []
        # Read stdout log first (flushed frequently in console subsystem) and eden_log.txt as backup
        for path, attr in ((self.stdout_path, "_stdout_offset"), (EDEN_LOG, "_log_offset")):
            if not path.is_file():
                continue
            off = getattr(self, attr, 0)
            size = path.stat().st_size
            if size < off:
                off = 0
            if size > off:
                with open(path, "rb") as fh:
                    fh.seek(off)
                    chunk = fh.read()
                    setattr(self, attr, fh.tell())
                lines.extend(chunk.decode("utf-8", errors="replace").splitlines())
        return lines

    def _read_new_out_lines(self) -> list[str]:
        if not self.cmd_out.is_file():
            return []
        size = self.cmd_out.stat().st_size
        if size < self._out_offset:
            self._out_offset = 0
        if size == self._out_offset:
            return []
        with open(self.cmd_out, "rb") as fh:
            fh.seek(self._out_offset)
            chunk = fh.read()
            self._out_offset = fh.tell()
        return chunk.decode("utf-8", errors="replace").splitlines()

    def send_btn_script(self, steps: list[str]) -> None:
        """Atomically write a .btn script for dsmod_harness to consume."""
        btn_path = Path(f"{self.prefix}.btn")
        tmp_path = Path(f"{self.prefix}.btn.tmp")
        tmp_path.write_text("\n".join(steps) + "\n", encoding="utf-8")
        os.replace(tmp_path, btn_path)

    def wait_btn_consumed(self, timeout: float = 10.0) -> bool:
        btn_path = Path(f"{self.prefix}.btn")
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if not btn_path.exists():
                return True
            time.sleep(0.1)
        return False

    def send_cmd(
        self,
        command: str,
        expect_substr: str | None = None,
        timeout: float = 20.0,
        settle_s: float = 0.25,
    ) -> list[str]:
        """Send one command to EDEN_DSMOD_CMD and collect resulting DSMod .out/log lines."""
        # Flush any old output
        self._read_new_log_lines()
        self._read_new_out_lines()

        op = command.strip().split()[0]
        uses_emit = op in (
            "readi", "readf", "hexdump", "chain", "ptrto", "findi", "findf", "sfind",
            "pairfind", "diff", "isnap", "idiff", "cscan", "cnarrow", "clist", "value",
            "memmap", "scanmem", "scancluster", "scanstr", "scanptr", "mgrfind",
        )

        tmp_path = Path(f"{self.cmd_file}.tmp")
        tmp_path.write_text(command.strip() + "\n", encoding="utf-8")
        os.replace(tmp_path, self.cmd_file)

        collected: list[str] = []
        deadline = time.monotonic() + timeout
        matched_at: float | None = None

        while time.monotonic() < deadline:
            if self.proc is not None and self.proc.poll() is not None:
                raise RuntimeError(f"eden-cli exited while running '{command}' (code={self.proc.returncode})")

            new_out = self._read_new_out_lines()
            for ln in new_out:
                collected.append(ln)

            if not uses_emit:
                new_log = self._read_new_log_lines()
                for ln in new_log:
                    if "DSMod " in ln or "hexdump base=" in ln:
                        m = re.search(
                            r"(DSMod .*|hexdump base=.*|\s+\+[0-9A-Fa-f]{4}:.*|\s+\[\+[0-9A-Fa-f]{3}\].*)",
                            ln,
                        )
                        clean = m.group(1) if m else ln
                        if clean not in collected:
                            collected.append(clean)

            if expect_substr is not None:
                if any(expect_substr in ln for ln in collected):
                    if matched_at is None:
                        matched_at = time.monotonic()
                    elif time.monotonic() - matched_at >= settle_s:
                        break
            elif collected:
                if matched_at is None:
                    matched_at = time.monotonic()
                elif time.monotonic() - matched_at >= settle_s:
                    break

            time.sleep(0.05)

        return collected

    def advance_to_gameplay(self, profile: dict[str, Any], max_wait_s: float = 90.0) -> list[str]:
        """Advance past logos, title screen & file select into live gameplay."""
        start = time.monotonic()
        map_name = profile["map_name"]
        coin = profile["coin"]
        hp = profile["hp"]
        hp_max = profile["hp_max"]
        confetti = profile["confetti"]
        print(
            f"[{self.tag}] Booting into live gameplay (target: coin={coin}, "
            f"hp={hp}/{hp_max}, confetti={confetti}/{profile['confetti_max']}, map={map_name})...",
            flush=True,
        )

        # Wait 6s for initial boot/logos, then send periodic A presses and probe RAM via .out
        time.sleep(6.0)
        attempt = 0
        while time.monotonic() - start < max_wait_s:
            attempt += 1
            self.send_btn_script(["A 180", "wait 1200", "A 180"])
            self.wait_btn_consumed(timeout=5.0)
            time.sleep(3.0)

            res = self.send_cmd(
                f"scancluster {coin} {hp} {hp_max} {confetti}",
                expect_substr="DSMod scancluster:",
                timeout=15.0,
            )
            cl = [ln for ln in res if "DSMod scancluster:" in ln]
            sres = self.send_cmd(
                f"scanstr {map_name}",
                expect_substr="DSMod scanstr ",
                timeout=15.0,
            )
            sl = [ln for ln in sres if "DSMod scanstr " in ln]
            cl_txt = cl[-1] if cl else "(no reply)"
            sl_txt = sl[-1] if sl else "(no reply)"
            print(f"[{self.tag}] attempt {attempt} ({time.monotonic()-start:.1f}s): {cl_txt} | {sl_txt}", flush=True)

            has_cluster = bool(cl and " 0 match(es)" not in cl[-1])
            has_map = bool(sl and ": 0 hit(s)" not in sl[-1])
            if has_cluster or (has_map and attempt >= 3):
                # Give scene load 2s to settle
                time.sleep(2.0)
                return cl + sl

        raise TimeoutError(f"Timed out after {max_wait_s}s waiting for live gameplay on {self.tag}")


def parse_cluster_matches(lines: list[str]) -> list[tuple[int, dict[int, int]]]:
    """Parse `DSMod cluster: N match(es) ... [ADDR v1@+0x... v2@+0x...]`."""
    results: list[tuple[int, dict[int, int]]] = []
    for ln in lines:
        for m in re.finditer(r"\[([0-9A-Fa-f]{8,16})([^\]]*)\]", ln):
            base = int(m.group(1), 16)
            offs: dict[int, int] = {}
            for om in re.finditer(r"v(\d+)@([+-]0x[0-9A-Fa-f]+)", m.group(2)):
                offs[int(om.group(1))] = int(om.group(2), 16)
            results.append((base, offs))
    return results


def parse_chain_line(lines: list[str]) -> tuple[int | None, list[int]]:
    """Parse `DSMod chain main+...: [addr]=ptr +0x...->ptr | @dst: i0 i1 i2 i3`."""
    for ln in lines:
        if "DSMod chain " in ln and "| @dst:" in ln:
            parts = ln.split("| @dst:")
            ints = [int(x) for x in parts[1].strip().split()]
            m = re.findall(r"->([0-9A-Fa-f]{8,16})", parts[0])
            final_ptr = int(m[-1], 16) if m else None
            return final_ptr, ints
    return None, []


def parse_readi_line(lines: list[str]) -> dict[int, int]:
    """Parse `DSMod read ADDR: +0:val +4:val ...` into {byte_offset: int32}."""
    out: dict[int, int] = {}
    for ln in lines:
        if "DSMod read " in ln:
            for m in re.finditer(r"\+(\d+):(-?\d+)", ln):
                out[int(m.group(1))] = int(m.group(2))
    return out


def parse_hexdump_bytes(lines: list[str]) -> bytes:
    """Parse primary block of `hexdump` lines (`  +0000: QWORD QWORD ...`) into raw bytes."""
    buf = bytearray()
    for ln in lines:
        m = re.match(r"^\s{2}\+([0-9A-Fa-f]{4}):(.*)$", ln)
        if not m:
            if ln.strip().startswith("[+"):
                break
            continue
        off = int(m.group(1), 16)
        words = m.group(2).strip().split()
        for w in words:
            if "?" in w:
                buf.extend(b"\x00" * 8)
            else:
                buf.extend(struct.pack("<Q", int(w, 16)))
        assert len(buf) >= off
    return bytes(buf)


def read_cstring_from_session(session: EdenSession, addr: int, max_len: int = 0x40) -> str:
    """Read a null-terminated ASCII/UTF-8 string from guest memory via hexdump."""
    res = session.send_cmd(f"hexdump {addr:X} {max_len}", expect_substr=f"hexdump base=", timeout=10.0)
    raw = parse_hexdump_bytes(res)
    nul = raw.find(b"\x00")
    if nul != -1:
        raw = raw[:nul]
    return raw.decode("utf-8", errors="replace")


def eval_point_chain(
    session: EdenSession,
    point: dict[str, Any],
    resolved_values: dict[str, Any] | None = None,
) -> tuple[int, Any]:
    """Resolve a declarative point definition matching Eden Duo's ModRuntime::ResolvePoint."""
    resolved_values = resolved_values or {}

    # Resolve base address (`main+0x...`)
    def resolve_main_off(tok: str) -> int:
        if not tok.startswith("main+"):
            raise ValueError(f"Unsupported base token: {tok}")
        moff = tok.split("main+", 1)[1].replace("0x", "").replace("0X", "")
        res = session.send_cmd(f"chain {moff}", expect_substr="DSMod chain ", timeout=10.0)
        m = re.search(r"\[([0-9A-Fa-f]{8,16})\]=", "\n".join(res))
        if not m:
            raise RuntimeError(f"Failed to resolve {tok}: {res}")
        return int(m.group(1), 16)

    def read_u64(addr: int) -> int:
        hd = session.send_cmd(f"hexdump {addr:X} 0x8", expect_substr="hexdump base=", timeout=10.0)
        raw = parse_hexdump_bytes(hd)
        return struct.unpack_from("<Q", raw, 0)[0]

    if "ptr" in point:
        hops = point["ptr"]
        address = resolve_main_off(str(hops[0]))
        for hop in hops[1:]:
            address = read_u64(address)
            if isinstance(hop, dict):
                off = int(str(hop.get("offset", "0")), 0)
                stride = int(str(hop.get("stride", "0")), 0)
                idx = int(str(hop.get("index", "0")), 0)
                if "index_bind" in hop:
                    bind = hop["index_bind"]
                    if bind not in resolved_values:
                        raise RuntimeError(f"Missing index_bind value '{bind}'")
                    idx = int(resolved_values[bind])
                address += off + idx * stride
            else:
                address += int(str(hop), 0)
        target_addr = address + int(str(point.get("offset", "0x0")), 0)
    elif "addr" in point:
        target_addr = resolve_main_off(str(point["addr"])) + int(str(point.get("offset", "0x0")), 0)
    else:
        raise ValueError(f"Point has neither ptr nor addr: {point}")

    ptype = point.get("type", "s32")
    count = int(point.get("count", 1))
    stride = int(point.get("stride", 0))

    if ptype == "cstring":
        # Eden Duo's ValueType::CString dereferences a const char* pointer at target_addr
        str_ptr = read_u64(target_addr)
        return target_addr, read_cstring_from_session(session, str_ptr, max_len=0x40)

    if count > 1 and ptype == "u8" and stride == 1:
        hd = session.send_cmd(f"hexdump {target_addr:X} {max(count, 8)}", expect_substr="hexdump base=", timeout=10.0)
        raw = parse_hexdump_bytes(hd)[:count]
        nul = raw.find(b"\x00")
        trimmed = raw[:nul] if nul != -1 else raw
        return target_addr, trimmed.decode("utf-8", errors="replace")

    aligned = target_addr & ~3
    shift_bytes = target_addr - aligned
    res = session.send_cmd(f"readi {aligned:X} 2", expect_substr="DSMod read ", timeout=10.0)
    words = parse_readi_line(res)
    raw = struct.pack("<ii", words.get(0, 0), words.get(4, 0))[shift_bytes:]
    if ptype == "s32":
        val: Any = struct.unpack_from("<i", raw, 0)[0]
    elif ptype == "u32":
        val = struct.unpack_from("<I", raw, 0)[0]
    elif ptype == "s16":
        val = struct.unpack_from("<h", raw, 0)[0]
    elif ptype == "u16":
        val = struct.unpack_from("<H", raw, 0)[0]
    elif ptype == "u8":
        val = raw[0]
    elif ptype == "s8":
        val = struct.unpack_from("<b", raw, 0)[0]
    elif ptype == "f32":
        val = struct.unpack_from("<f", raw, 0)[0]
    elif ptype == "u64":
        val = struct.unpack_from("<Q", raw, 0)[0]
    elif ptype == "s64":
        val = struct.unpack_from("<q", raw, 0)[0]
    else:
        raise ValueError(f"Unsupported type: {ptype}")

    if isinstance(val, int):
        if "shift" in point:
            val = (val & 0xFFFFFFFFFFFFFFFF) >> int(point["shift"])
        if "mask" in point:
            val = val & int(str(point["mask"]), 0)

    return target_addr, val


def cmd_boot_test(args: argparse.Namespace) -> int:
    profile = load_save_profile(args.save)
    dst = swap_save(args.save)
    print(f"[OK] Swapped {args.save} into {dst}")
    with EdenSession(f"boot_{args.save}") as sess:
        cluster_res = sess.advance_to_gameplay(profile, max_wait_s=args.timeout)
        for ln in cluster_res:
            print("  ", ln)
    return 0


def cmd_run(args: argparse.Namespace) -> int:
    profile = load_save_profile(args.save)
    dst = swap_save(args.save)
    print(f"[OK] Swapped {args.save} into {dst}")
    with EdenSession(f"cmd_{args.save}") as sess:
        cluster_res = sess.advance_to_gameplay(profile, max_wait_s=args.timeout)
        for ln in cluster_res:
            print("  ", ln)
        for c in args.commands:
            print(f"\n>>> {c}", flush=True)
            expect = None
            op = c.strip().split()[0]
            if op in ("findi", "findf"):
                expect = "DSMod find "
            elif op == "ptrto":
                expect = "DSMod ptrto "
            elif op == "cluster":
                expect = "DSMod cluster:"
            elif op in ("readi", "readf"):
                expect = "DSMod read "
            elif op == "hexdump":
                expect = "hexdump base="
            elif op == "chain":
                expect = "DSMod chain "
            elif op == "sfind":
                expect = "DSMod sfind "
            elif op == "mgrfind":
                expect = "DSMod mgrfind="
            elif op == "vfind":
                expect = "DSMod vfind "
            elif op == "objfind":
                expect = "DSMod objfind "
            elif op == "pairfind":
                expect = "DSMod pairfind "
            elif op == "memmap":
                expect = "DSMod memmap:"
            elif op == "scanmem":
                expect = "DSMod scanmem "
            elif op == "scancluster":
                expect = "DSMod scancluster:"
            elif op == "scanstr":
                expect = "DSMod scanstr "
            elif op == "scanptr":
                expect = "DSMod scanptr "
            out = sess.send_cmd(c, expect_substr=expect, timeout=30.0, settle_s=0.4)
            for ln in out:
                print("  ", ln)
    return 0


def decode_f64_hi(exp: int, mant: int) -> int:
    """Mirror the derived IEEE-754 double decoder in package JSON."""
    if exp < 1023:
        return 0
    return round((1.0 + mant / 1048576.0) * (1 << (exp - 1023)))


def cmd_verify(args: argparse.Namespace) -> int:
    json_path = Path(args.json)
    data = json.loads(json_path.read_text(encoding="utf-8"))
    points: dict[str, dict[str, Any]] = data.get("points", {})
    if not points:
        print(f"ERROR: No points found in {json_path}", file=sys.stderr)
        return 1

    all_ok = True
    for save_name in ("save_a", "save_b"):
        profile = load_save_profile(save_name)
        raw_pouch = profile["raw"]["Pouch"]
        world_u16 = struct.unpack("<H", profile["world_name"].encode("ascii")[:2])[0]
        course_u16 = struct.unpack("<H", profile["course_name"].encode("ascii")[:2])[0]
        map_id4 = struct.unpack("<I", profile["map_name"].encode("ascii")[:4])[0]

        expected: dict[str, Any] = {
            "hp": profile["hp"],
            "hp_max": profile["hp_max"],
            "coins": profile["coin"],
            "area.world": profile["world_name"],
            "area.world_u16": world_u16,
            "area.course_u16": course_u16,
            "area.map_id4": map_id4,
            "area.map_static_id4": map_id4,
            "area.map_b": profile["map_name"],
            "toads.total_rescued": raw_pouch.get("kinopio_point"),
            "record.total_coins": raw_pouch["record"].get("total_get_coin"),
            "record.shop_coins": raw_pouch.get("shop_cumulative_coin"),
        }
        # Expected equipped bag indices & durability values
        for cat in ("hammer", "boots", "amulet"):
            for i, slot in enumerate(profile[cat]):
                expected[f"equip.{cat}{i}.bag_idx"] = slot.get("bag_index", -1)
                if cat in ("hammer", "boots") and slot.get("bag_index", -1) >= 0:
                    expected[f"equip.{cat}{i}.used_endurance"] = slot.get("usedEndurance", 0)
                    expected[f"equip.{cat}{i}.used_break_rate"] = slot.get("usedBreakRate", 0)

        dst = swap_save(save_name)
        print(f"\n=== Cold-restart verification on {save_name} ({dst}) ===", flush=True)
        resolved: dict[str, Any] = {}
        with EdenSession(f"verify_{save_name}") as sess:
            sess.advance_to_gameplay(profile, max_wait_s=args.timeout)
            for name, pt in points.items():
                addr, val = eval_point_chain(sess, pt, resolved)
                resolved[name] = val
                exp = expected.get(name)
                if exp is not None:
                    ok = val == exp
                    status = "PASS" if ok else "FAIL"
                    if not ok:
                        all_ok = False
                    print(f"  [{status}] {name:30s} @ 0x{addr:012X} = {val!r} (expected {exp!r})")
                else:
                    print(f"  [INFO] {name:30s} @ 0x{addr:012X} = {val!r}")

            # Verify derived confetti / confetti_max decoding
            conf_val = decode_f64_hi(resolved["confetti.exp"], resolved["confetti.mant"])
            conf_max_val = decode_f64_hi(resolved["confetti_max.exp"], resolved["confetti_max.mant"])
            for dname, dval, dexp in (
                ("derived.confetti", conf_val, profile["confetti"]),
                ("derived.confetti_max", conf_max_val, profile["confetti_max"]),
            ):
                ok = dval == dexp
                if not ok:
                    all_ok = False
                print(f"  [{'PASS' if ok else 'FAIL'}] {dname:30s} = {dval!r} (expected {dexp!r})")

    print("\n=== VERIFICATION RESULT:", "ALL PASSED ===" if all_ok else "FAILED ===")
    return 0 if all_ok else 1


def main() -> int:
    parser = argparse.ArgumentParser(description="Headless Eden Duo memory scanner for Paper Mario: TOK")
    sub = parser.add_subparsers(dest="subcmd", required=True)

    p_boot = sub.add_parser("boot-test", help="Swap save, boot into gameplay, locate Pouch cluster")
    p_boot.add_argument("save", choices=["save_a", "save_b"])
    p_boot.add_argument("--timeout", type=float, default=90.0)
    p_boot.set_defaults(func=cmd_boot_test)

    p_cmd = sub.add_parser("cmd", help="Boot into gameplay and execute console commands")
    p_cmd.add_argument("save", choices=["save_a", "save_b"])
    p_cmd.add_argument("--timeout", type=float, default=90.0)
    p_cmd.add_argument("commands", nargs="+")
    p_cmd.set_defaults(func=cmd_run)

    p_ver = sub.add_parser("verify", help="Cold-restart verify all chains in JSON on save_a and save_b")
    p_ver.add_argument("--json", default=str(REPO_ROOT / "package" / "dualscreen" / "E74395F066FD8CCB.json"))
    p_ver.add_argument("--timeout", type=float, default=90.0)
    p_ver.set_defaults(func=cmd_verify)

    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    raise SystemExit(main())
