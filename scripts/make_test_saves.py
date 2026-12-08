#!/usr/bin/env python3
"""Generate differential test saves (save_a and save_b) for Paper Mario: The Origami King.

Save format (confirmed against refs/tok-save-editor/Paper Mario TOK Save Editor/):
  - data00.bin is a UTF-8 JSON document with LF line endings, 2-space indentation,
    " : " key/value spacing, escaped forward slashes ("\\/"), and two-line empty
    objects/arrays, immediately followed by an 8-character lowercase ASCII hex
    CRC-32B checksum (IEEE 802.3: poly=0xEDB88320, init=0xFFFFFFFF, xorout=0xFFFFFFFF,
    big-endian hex string) computed over all bytes preceding the final 8 bytes.
  - cf.bin is copied unchanged alongside each edited data00.bin.
"""

from __future__ import annotations

import copy
import hashlib
import json
import re
import shutil
import sys
import zlib
from pathlib import Path
from typing import Any


REPO_ROOT = Path(__file__).resolve().parent.parent
BASE_SAVE_DIR = REPO_ROOT / "local" / "saves" / "base" / "100pct"
GENERATED_ROOT = REPO_ROOT / "local" / "saves" / "generated"

EMPTY_OBJ_RE = re.compile(r"^([ ]*)(.*?) : \{\}(,?)$", re.MULTILINE)
EMPTY_ARR_RE = re.compile(r"^([ ]*)(.*?) : \[\](,?)$", re.MULTILINE)

SAVE_PROFILES: dict[str, dict[str, Any]] = {
    "save_a": {
        "hp": 47,
        "hp_max": 115,
        "coin": 13579,
        "confetti_paper": 111,
        "confetti_paper_max": 500,
        # First two equipped slots for boots and hammer (bag indices resolved dynamically)
        "equipped_durability": {
            "boots": [
                {"usedEndurance": 101, "usedBreakRate": 102},
                {"usedEndurance": 2, "usedBreakRate": 1},
            ],
            "hammer": [
                {"usedEndurance": 201, "usedBreakRate": 202},
                {"usedEndurance": 3, "usedBreakRate": 2},
            ],
        },
    },
    "save_b": {
        "hp": 93,
        "hp_max": 145,
        "coin": 24680,
        "confetti_paper": 333,
        "confetti_paper_max": 750,
        "equipped_durability": {
            "boots": [
                {"usedEndurance": 301, "usedBreakRate": 302},
                {"usedEndurance": 5, "usedBreakRate": 4},
            ],
            "hammer": [
                {"usedEndurance": 401, "usedBreakRate": 402},
                {"usedEndurance": 7, "usedBreakRate": 6},
            ],
        },
    },
}


def crc32b_reference(data: bytes) -> str:
    """Direct port of DamienG.Security.Cryptography.Crc32 (refs/tok-save-editor/Crc32.cs)."""
    polynomial = 0xEDB88320
    table = []
    for i in range(256):
        entry = i
        for _ in range(8):
            if entry & 1:
                entry = (entry >> 1) ^ polynomial
            else:
                entry >>= 1
        table.append(entry)

    crc = 0xFFFFFFFF
    for b in data:
        crc = (crc >> 8) ^ table[(b ^ crc) & 0xFF]
    final = (~crc) & 0xFFFFFFFF
    return f"{final:08x}"


def crc32b_zlib(data: bytes) -> str:
    """Standard IEEE CRC-32B via zlib, matching Crc32.cs."""
    return f"{zlib.crc32(data) & 0xFFFFFFFF:08x}"


def serialize_tok_json(obj: dict[str, Any]) -> bytes:
    """Serialize data00.bin JSON in the exact format written by Paper Mario: TOK."""
    text = json.dumps(obj, indent=2, ensure_ascii=False, separators=(",", " : "))
    text = text.replace("/", "\\/")
    text = EMPTY_OBJ_RE.sub(
        lambda m: f"{m.group(1)}{m.group(2)} : {{\n{m.group(1)}}}{m.group(3)}",
        text,
    )
    text = EMPTY_ARR_RE.sub(
        lambda m: f"{m.group(1)}{m.group(2)} : [\n{m.group(1)}]{m.group(3)}",
        text,
    )
    return text.encode("utf-8")


def load_data00(path: Path) -> tuple[dict[str, Any], bytes, str]:
    raw = path.read_bytes()
    if len(raw) < 16:
        raise ValueError(f"{path} is too short ({len(raw)} bytes)")
    body = raw[:-8]
    stored_crc = raw[-8:].decode("ascii")
    expected_ref = crc32b_reference(body)
    expected_zlib = crc32b_zlib(body)
    if expected_ref != expected_zlib:
        raise AssertionError(f"CRC implementation mismatch: {expected_ref} != {expected_zlib}")
    if stored_crc != expected_ref:
        raise ValueError(f"{path} has invalid CRC32B: stored={stored_crc}, computed={expected_ref}")
    parsed = json.loads(body.decode("utf-8"))
    return parsed, raw, stored_crc


def apply_profile(base_data: dict[str, Any], profile: dict[str, Any]) -> tuple[dict[str, Any], list[str]]:
    data = copy.deepcopy(base_data)
    header = data["Header"]
    pouch = data["Pouch"]

    pouch["hp"] = profile["hp"]
    pouch["hp_max"] = profile["hp_max"]
    pouch["coin"] = profile["coin"]
    pouch["confetti_paper"] = profile["confetti_paper"]
    pouch["confetti_paper_max"] = profile["confetti_paper_max"]

    # Keep file-select Header preview in sync with live Pouch values.
    header["HP"] = profile["hp"]
    header["MaxHP"] = profile["hp_max"]
    header["Coin"] = profile["coin"]

    equipment = pouch["equipment"]
    bag = equipment["bag"]
    slot_notes: list[str] = []

    for category, slot_edits in profile["equipped_durability"].items():
        equipped_indices = equipment.get(category, [])
        for equip_pos, values in enumerate(slot_edits):
            if equip_pos >= len(equipped_indices):
                raise ValueError(f"Missing equipped {category}[{equip_pos}] in base save")
            bag_idx = equipped_indices[equip_pos]
            bag_key = str(bag_idx)
            if bag_key not in bag:
                raise ValueError(f"Equipped {category}[{equip_pos}] points to missing bag[{bag_key}]")
            entry = bag[bag_key]
            entry["usedEndurance"] = values["usedEndurance"]
            entry["usedBreakRate"] = values["usedBreakRate"]
            slot_notes.append(
                f"{category}[{equip_pos}] -> bag[{bag_key}] ({entry['itemId']}): "
                f"usedEndurance={entry['usedEndurance']}, usedBreakRate={entry['usedBreakRate']}"
            )

    return data, slot_notes


def write_and_verify(out_dir: Path, data: dict[str, Any], profile: dict[str, Any], base_cf: Path) -> str:
    out_dir.mkdir(parents=True, exist_ok=True)
    body = serialize_tok_json(data)
    crc_ref = crc32b_reference(body)
    crc_zlib = crc32b_zlib(body)
    assert crc_ref == crc_zlib, f"CRC mismatch: {crc_ref} vs {crc_zlib}"

    out_data00 = out_dir / "data00.bin"
    out_data00.write_bytes(body + crc_ref.encode("ascii"))

    out_cf = out_dir / "cf.bin"
    shutil.copyfile(base_cf, out_cf)

    # Re-read and verify both data00.bin and cf.bin from disk.
    reloaded, _, verified_crc = load_data00(out_data00)
    assert verified_crc == crc_ref
    pouch = reloaded["Pouch"]
    header = reloaded["Header"]
    for key in ("hp", "hp_max", "coin", "confetti_paper", "confetti_paper_max"):
        assert pouch[key] == profile[key], f"Mismatch for Pouch.{key}: {pouch[key]} != {profile[key]}"
    assert header["HP"] == profile["hp"]
    assert header["MaxHP"] == profile["hp_max"]
    assert header["Coin"] == profile["coin"]

    eq = pouch["equipment"]
    for category, slot_edits in profile["equipped_durability"].items():
        for equip_pos, values in enumerate(slot_edits):
            bag_key = str(eq[category][equip_pos])
            item = eq["bag"][bag_key]
            assert item["usedEndurance"] == values["usedEndurance"]
            assert item["usedBreakRate"] == values["usedBreakRate"]

    src_cf_sha = hashlib.sha256(base_cf.read_bytes()).hexdigest()
    dst_cf_sha = hashlib.sha256(out_cf.read_bytes()).hexdigest()
    assert src_cf_sha == dst_cf_sha, "cf.bin copy checksum mismatch"

    return verified_crc


def main() -> int:
    base_data00 = BASE_SAVE_DIR / "data00.bin"
    base_cf = BASE_SAVE_DIR / "cf.bin"

    if not base_data00.is_file():
        print(f"ERROR: Missing base save: {base_data00}", file=sys.stderr)
        return 1
    if not base_cf.is_file():
        print(f"ERROR: Missing base config: {base_cf}", file=sys.stderr)
        return 1

    base_data, base_raw, base_crc = load_data00(base_data00)

    # Round-trip self-test: ensure our serializer reproduces base data00.bin byte-for-byte.
    roundtrip_body = serialize_tok_json(base_data)
    roundtrip_crc = crc32b_reference(roundtrip_body)
    if roundtrip_body + roundtrip_crc.encode("ascii") != base_raw:
        print("ERROR: Round-trip serialization does not match base data00.bin byte-for-byte!", file=sys.stderr)
        return 1
    print(f"[OK] Base save verified (round-trip byte-for-byte match, len={len(base_raw)}, crc32b={base_crc})")

    for name, profile in SAVE_PROFILES.items():
        edited, slot_notes = apply_profile(base_data, profile)
        out_dir = GENERATED_ROOT / name
        crc = write_and_verify(out_dir, edited, profile, base_cf)
        print(
            f"[OK] Generated {out_dir.relative_to(REPO_ROOT)}/data00.bin "
            f"(crc32b={crc}, HP={profile['hp']}/{profile['hp_max']}, "
            f"Coins={profile['coin']}, Confetti={profile['confetti_paper']}/{profile['confetti_paper_max']})"
        )
        for note in slot_notes:
            print(f"     - {note}")
        print(f"     - cf.bin copied unchanged (verified SHA-256)")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
