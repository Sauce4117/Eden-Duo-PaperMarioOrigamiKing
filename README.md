# OrigamiKing Dual-Screen Companion (`v0.3.0`)

A dual-screen companion mod (`0100A3900C3E2000-OrigamiKing-0.3.0.dsmod.zip`) for **Paper Mario: The Origami King** (`1.0.1`) designed for **Eden Duo** and **Peanuts Native**.

- **Title ID:** `0100A3900C3E2000`
- **Main Build ID:** `E74395F066FD8CCB51EC17B39B3DA2C8CF520089` (`1.0.1`)
- **Version:** `0.3.0`
- **Native Module:** `android-arm64-v8a` (`0100A3900C3E2000.so`) with declarative fallback

---

## Features

### 1. Field Tab (Overworld & Battle HUD)
- **Standby Auto-Switch:** Automatically fades between Standby and the live Field screen based on in-game state (with an optional toggle to enter Standby during cutscenes).
- **Overworld Dashboard:**
  - Live **HP** and **Confetti** gauges with progress bars.
  - Live **Coins** counter.
  - **Multi-Member Partner Card:** Adapts cleanly for 0 (*Traveling Solo*), 1, 2, or 3 active companions with portraits and names.
  - **Current Area Collectibles:** Live `found / total` counts for **Toads**, **Not-Bottomless Holes**, **? Blocks**, and **Treasures** in the current zone.
- **Adaptive Battle HUD** *(automatically replaces overworld cards during combat)*:
  - **Top Status Bar:** Displays current wave, battle phase, and **Lineup Attack Bonus** indicator.
  - **Adaptive Enemy Species Columns:** Scales for 1 enemy group (centered card), 2 groups (side-by-side), or 3+ groups (horizontally scrollable columns), showing enemy name, count badge (`xN`), ATK, threat/strategy tag (*Spiked*, *Flying*, *Boss*, *Normal*), and per-unit segmented HP bars.
  - **Bottom Combat Strip:** Displays **Mario HP** alongside 0, 1, or 2 **Battle Partners** and their active status.

### 2. Gear Tab (Weapons & Accessories)
- **Hammers (4 slots) & Boots (4 slots):** Shows weapon icons, names, damage/trait stats, and remaining hits (color-coded for infinite `∞`, normal, or low durability).
- **Equipped Accessories (6 slots):** Displays up to 6 equipped accessories with icons, names, and empty-slot states.
- **Mod-Friendly:** Resolves names and stats dynamically without hardcoding vanilla-only assumptions, supporting infinite-durability gear and RomFS mods such as *Paper Mario: The Origami King – Refolded*.

### 3. Map Tab (Interactive Region Maps)
- **Region Selector:** Vertical tabs for **Red**, **Blue**, **Yellow**, **Purple**, **Green**, and **Final** regions.
- **Composited RomFS Region Maps:** Renders region map artwork decoded at runtime from your own game files (gated until the World Map / Sea Chart is unlocked).
- **Interactive Pins & Live Marker:** Displays visited pins, muted unvisited dots, floating zone labels, and a live **Mario position marker**, with **Zoom (`-` / `+`)** and **Follow / Fit** controls.
- **Zone Callout Bar:** Tap any visited zone pin to inspect its **Toads**, **Holes**, **? Blocks**, and **Treasures** counts.

### 4. Progress Tab (Global & Regional Completion)
- **All Collectables Strip:** Tracks overall campaign progress across **Toads** (`416`), **Holes** (`383`), **? Blocks** (`368`), and **Treasures** (`120`).
- **Region Completion Breakdown:** Filterable by **Red**, **Blue**, **Yellow**, **Purple**, **Green**, and **Final** streamer tabs with per-zone completion across all 4 collectible categories.

### 5. Settings, Cheats, Controls & Clean-Room Design
- **Persistent Area Header:** Color-coded region title and current area name with a **Settings** gear button.
- **Companion Settings:**
  - *Show unvisited areas in Progress*
  - *Spoiler-safe Partner card*
  - *Show live weapon damage*
  - *Standby during cutscenes*
- **Cheats Tab** *(inside the Settings overlay; all toggles default to Off)*:
  - **Movement / Exploration:** *Movement Speed* (`Off`, `1.5x` Rabbit Espresso, `2x`, `4x`), *Star Power*, *Infinite Health*, and *Infinite Confetti*.
  - **Max Health Points:** *Fine Tune Max HP* (`-5` / `+5`), *Quick Select Max HP* (`50`, `150`, `300`, `500`), and *Restore Max HP to Session Start* (with a warning that Max HP changes persist in manual or auto-saves).
  - **Battle Adjustments:** *Weak Enemies* (drops weak non-boss enemies to 1 HP at battle start), *Action Count = 5*, and *Infinite Weapon Durability* (plus overworld enemies defeated on hammer/jump when HP ≥ 300).
- **Input & Feedback:** Full touch support, D-pad/controller navigation highlight, and configurable system haptics.
- **Clean-Room Package:** Ships only original 9-slice UI graphics and the open-license Nunito Bold bitmap font; all game icons, maps, and text are resolved dynamically at runtime from your own game files.

---

## Installation

1. Download `0100A3900C3E2000-OrigamiKing-0.3.0.dsmod.zip` from the **Releases** page.
2. Import or install the `.dsmod.zip` package in **Eden Duo** or **Peanuts Native**.
3. Launch *Paper Mario: The Origami King* (`1.0.1`).

---

## License

- Native module source (`module/src/main.cpp`): `GPL-3.0-or-later`
- Bundled font (`nunito_bold`): See `LICENSE-Nunito.txt` inside the package.
