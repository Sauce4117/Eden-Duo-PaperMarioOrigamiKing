# Paper Mario: The Origami King — Technical Data Map

- **Title ID:** `0100A3900C3E2000`
- **Target Version:** `1.0.1` (`v65536`)
- **Main NSO Build ID (Full):** `E74395F066FD8CCB51EC17B39B3DA2C8CF520089`
- **Main NSO Build ID (16-char):** `E74395F066FD8CCB`
- **Scope:** RAM offsets, Switch hash-table schemas, Zone/Map IDs, Item/Weapon/Accessory/Partner IDs, and RomFS asset/texture container formats (no copyrighted assets or MSBT text dumps).

---

## 1. Base Pointers & `Pouch` Struct Offsets

| Symbol / Field | Pointer / Address | Offset | Type | Notes |
| :--- | :--- | :--- | :--- | :--- |
| `Pouch` base pointer (`P`) | `[main+0x184A078]` | — | `u64` | Single-hop pointer into Switch Alias region |
| `SwitchMgr` base pointer (`S`) | `[main+0x184A080]` | — | `u64` | Single-hop pointer to `GS` / `GF` hash tables |
| `world_name` | `P` | `+0x00` | `char[16]` | Null-terminated ASCII (`W0`–`W7`; also mirrored at `main+0x184A078`) |
| `course_name` | `P` | `+0x10` | `char[16]` | Null-terminated ASCII (e.g. `W6C2`) |
| `map_name` | `P` | `+0x20` | `char[64]` | Null-terminated ASCII (e.g. `W6C2_StairRoomC`; static mirror at `main+0x17F0C18`) |
| `hp` | `P` | `+0x140` | `s32` | Current HP |
| `hp_max` | `P` | `+0x144` | `s32` | Max HP (damage bonus = `min(8, hp_max / 20)`) |
| `coin` | `P` | `+0x148` | `s32` | Current Coins |
| `confetti_paper` | `P` | `+0x150` | `f64` | IEEE-754 double (`P+0x154` holds exp + 20-bit mantissa) |
| `confetti_paper_max` | `P` | `+0x158` | `f64` | IEEE-754 double (`P+0x15C` holds exp + 20-bit mantissa) |
| `total_get_coin` | `P` | `+0x12E8` | `s32` | Lifetime Coins earned |
| `hammer[0..3]` | `P` | `+0x14F8` | `s32[4]` | Bag indices (`-1` = empty) |
| `boots[0..3]` | `P` | `+0x1508` | `s32[4]` | Bag indices (`-1` = empty) |
| `amulet[0..5]` | `P` | `+0x1518` | `s32[6]` | Equipped accessory bag indices (`-1` = empty) |
| `bag[0..127]` | `P` | `+0x1530` | `Entry[128]` | `20` bytes (`0x14`) per entry (see below) |
| `kinopio_point` | `P` | `+0x2258` | `s32` | Total rescued Toads (`0..416`) |
| `shop_cumulative_coin` | `P` | `+0x2268` | `s32` | Cumulative shop spending |

### `Pouch.bag[i]` Entry Layout (`P + 0x1530 + idx * 0x14`)

| Offset | Type | Field | Notes |
| :--- | :--- | :--- | :--- |
| `+0x00` | `s32` | `item_id` | Index into `s_itemData` (`-1` = empty) |
| `+0x04` | `s32` | `used_endurance` | Uses in battle (`base_hits - used_endurance` = guaranteed hits left) |
| `+0x08` | `s32` | `used_break_rate` | Accumulated break/wear counter |
| `+0x0C` | `s32` | `type` | Item category enum |
| `+0x10` | `s32` | `stack_count` | Stack count |

---

## 2. `GS` & `GF` Hash-Table Flag Schemas (`[main+0x184A080]`)

`SwitchMgr` (`S = [main+0x184A080]`) stores `libc++` `std::unordered_map<std::string, T>` linked buckets:

| Header Field (`u64` array at `S`) | Value |
| :--- | :--- |
| `S + 0x10` (`hdr[2]`) | `GS` (`unordered_map<std::string, s32>`) first-node pointer (`__p1_`) |
| `S + 0x18` (`hdr[3]`) | `GS` element count (`~1358`) |
| `S + 0x38` (`hdr[7]`) | `GF` (`unordered_map<std::string, bool>`) first-node pointer (`__p1_`) |
| `S + 0x40` (`hdr[8]`) | `GF` element count (`~8034`) |

Each `0x30`-byte bucket node has:
- `+0x00` (`u64`): `next` node pointer
- `+0x10` (`24B`): `libc++` `std::string` (`(b[0] & 1) == 0` -> SSO len `b[0] >> 1`, chars at `+0x11`; else `size` at `+0x18`, `ptr` at `+0x20`)
- `+0x28`: value (`s32` in `GS`, `u8` bool in `GF`)

### Key Flag Patterns

| Table | Pattern | Meaning |
| :--- | :--- | :--- |
| `GS` | `GS_SearchKNP_Phase_<id>` | Toad rescue state (`val >= 3` = rescued; `<id>` maps via `data_search_knp.elf.zst`) |
| `GS` | `Switch_<zone>_*Hatena* / *Block* / *Renga*_ItemCount` | `?` Block hit (`val > 0`, excluding `SaveBlock`, `WoodBox`, `TreasureBox`) |
| `GS` | `Switch_<zone>_*TreasureBox*_ItemCount` | Collectible Treasure chest opened (`val > 0`) |
| `GF` | `GF_HOLE_<zone>_*` | Not-Bottomless Hole repaired (`val != 0`) |
| `GF` | `SysItem_COLLECT_*` | Global Collectible Treasure obtained (`val != 0`) |
| `GF` | `GF_Achieve_<zone>_{Kinopio,Hole,Block,Collectable}` | 100% category completion badge for that zone (`val != 0`) |
| `GF` | `GF_SYS_Enter_<zone>` | Zone visited/discovered (`GF_SYS_Enter_W1G1` also unlocks World Map) |
| `GF` | `GF_W0C1_FoldRoom_WelcomeTalk`, `GF_SYS_Enter_W0C1` | `W0` opening cutscene complete / playable field active |
| `GF` | `GF_W0C1_HelpOlivia_HelpOlivia` | Olivia rescued / joined Mario |

---

## 3. Complete Zone & Map ID Table (`W0`–`W7`)

`map_id4` is the little-endian `u32` of the first 4 ASCII bytes of `map_name` (`P+0x20`).

| Region | Zone Code | `map_id4` (LE `u32`) | Area Name | Toads / Holes / Blocks / Treasures |
| :--- | :--- | :--- | :--- | :--- |
| `W0` Prologue | `W0C1` | `0x31433057` | Peach's Castle | — |
| `W0` Prologue | `W0C2` | `0x32433057` | Peach's Castle | — |
| `W0` Prologue | `W0G1` | `0x31473057` | Prologue | — |
| `W1` Red Streamer | `W1C1` | `0x31433157` | Whispering Woods | `12 / 25 / 10 / 3` |
| `W1` Red Streamer | `W1G1` | `0x31473157` | Toad Town | `18 / 16 / 9 / 3` |
| `W1` Red Streamer | `W1C2` | `0x32433157` | Graffiti Underground | `10 / 5 / 2 / 1` |
| `W1` Red Streamer | `W1G2` | `0x32473157` | Picnic Road | `21 / 30 / 7 / 1` |
| `W1` Red Streamer | `W1G3` | `0x33473157` | Overlook Mountain | `26 / 19 / 8 / 5` |
| `W1` Red Streamer | `W1C3` | `0x33433157` | Earth Vellumental Temple | `15 / 11 / 12 / 2` |
| `W1` Red Streamer | `W1C4` | `0x34433157` | Overlook Tower | `14 / 3 / 4 / 0` |
| `W2` Blue Streamer | `W2G1` | `0x31473257` | Autumn Mountain | `28 / 18 / 5 / 5` |
| `W2` Blue Streamer | `W2C1` | `0x31433257` | Chestnut Valley | `12 / 15 / 3 / 4` |
| `W2` Blue Streamer | `W2C2` | `0x32433257` | Water Vellumental Shrine | `11 / 10 / 13 / 3` |
| `W2` Blue Streamer | `W2C3` | `0x33433257` | Eddy River | `0 / 8 / 0 / 0` |
| `W2` Blue Streamer | `W2G2` | `0x32473257` | Shogun Studios | `53 / 21 / 9 / 6` |
| `W2` Blue Streamer | `W2C4` | `0x34433257` | Ninja Attraction | `10 / 2 / 7 / 1` |
| `W2` Blue Streamer | `W2C5` | `0x35433257` | Big Sho' Theater | `1 / 0 / 0 / 1` |
| `W3` Yellow Streamer | `W3G1` | `0x31473357` | Sweetpaper Valley | `0 / 6 / 0 / 0` |
| `W3` Yellow Streamer | `W3C1` | `0x31433357` | Breezy Tunnel | `1 / 1 / 1 / 2` |
| `W3` Yellow Streamer | `W3G3` | `0x33473357` | Shroom City | `43 / 7 / 9 / 3` |
| `W3` Yellow Streamer | `W3G2` | `0x32473357` | Scorching Sandpaper Desert | `25 / 11 / 8 / 0` |
| `W3` Yellow Streamer | `W3C2` | `0x32433357` | Scorching Sandpaper Minor | `0 / 0 / 0 / 0` |
| `W3` Yellow Streamer | `W3_WEST` | — (`W3G2` sub) | Sandpaper West | `8 / 3 / 1 / 0` |
| `W3` Yellow Streamer | `W3_EAST` | — (`W3G2` sub) | Sandpaper East | `8 / 3 / 0 / 0` |
| `W3` Yellow Streamer | `W3_FWEST` | — (`W3G2` sub) | Sandpaper Far West | `5 / 4 / 0 / 0` |
| `W3` Yellow Streamer | `W3_FEAST` | — (`W3G2` sub) | Sandpaper Far East | `5 / 5 / 0 / 1` |
| `W3` Yellow Streamer | `W3C3` | `0x33433357` | Fire Vellumental Cave | `0 / 10 / 16 / 1` |
| `W3` Yellow Streamer | `W3C4` | `0x34433357` | Temple of Shrooms | `42 / 21 / 6 / 1` |
| `W4` Purple Streamer | `W4G1` | `0x31473457` | The Great Sea | `22 / 32 / 183 / 5` |
| `W4` Purple Streamer | `W4C1` | `0x31433457` | The Princess Peach | `11 / 20 / 2 / 3` |
| `W4` Purple Streamer | `W4C2` | `0x32433457` | Ice Vellumental Mountain | `0 / 19 / 10 / 5` |
| `W4` Purple Streamer | `W4_DIAM` | — (`W4G1` sub) | Diamond Island | `0 / 0 / 0 / 0` |
| `W4` Purple Streamer | `W4C3` | `0x33433457` | Sea Tower | `0 / 18 / 5 / 1` |
| `W5` Green Streamer | `W5G1` | `0x31473557` | Shangri-Spa | `19 / 10 / 7 / 5` |
| `W5` Green Streamer | `W5C2` | `0x32433557` | Spring of Jungle Mist | `0 / 11 / 5 / 4` |
| `W5` Green Streamer | `W5C1` | `0x31433557` | Spring of Rainbows | `0 / 3 / 2 / 1` |
| `W5` Green Streamer | `W5C3` | `0x33433557` | Bowser's Castle | `0 / 16 / 7 / 2` |
| `W6` Final Area | `W6C1` | `0x31433657` | Hotfoot Crater | `0 / 0 / 0 / 0` |
| `W6` Final Area | `W6C2` | `0x32433657` | Origami Castle | `0 / 0 / 0 / 0` |
| `W7` Hub | `W7C1` | `0x31433757` | Battle Lab | — |
| `W7` Hub | `W7C2` | `0x32433757` | Cafe | — |

---

## 4. Weapons, Accessories, & Partners

### Weapons (`item_id` 27–44, `ItemIcon.bntx.zst`)

| ID | Name | Base DMG | Trait | Base Hits | `ItemIcon` Texture |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `27` | Boots | `8` | `Line` | `∞` | `Bicon_BOOTS` |
| `28` | Hammer | `14` | `2x2` | `∞` | `Hicon_HAMMER` |
| `29` | Shiny Boots | `12` | `Line` | `32` | `Bicon_SILVER_BOOTS` |
| `30` | Flashy Boots | `15` | `Line` | `32` | `Bicon_SUPER_BOOTS` |
| `31` | Legendary Boots | `18` | `Line` | `32` | `Bicon_GREAT_BOOTS` |
| `32` | Gold Boots | `14` | `Coins` | `32` | `Bicon_GOLD_BOOTS` |
| `33` | Iron Boots | `10` | `Spikes` | `24` | `Bicon_IRON_BOOTS` |
| `34` | Shiny Iron Boots | `14` | `Spikes` | `24` | `Bicon_STEEL_BOOTS` |
| `35` | Flashy Iron Boots | `17` | `Spikes` | `24` | `Bicon_SUPER_IRON_BOOTS` |
| `36` | Legendary Iron Boots | `20` | `Spikes` | `24` | `Bicon_SUPER_STEEL_BOOTS` |
| `37` | Shiny Hammer | `22` | `2x2` | `32` | `Hicon_SILVER_HAMMER` |
| `38` | Flashy Hammer | `27` | `2x2` | `32` | `Hicon_SUPER_HAMMER` |
| `39` | Legendary Hammer | `34` | `2x2` | `32` | `Hicon_GREAT_HAMMER` |
| `40` | Gold Hammer | `26` | `Coins` | `32` | `Hicon_GOLDEN_HAMMER` |
| `41` | Hurlhammer | `20` | `Throw` | `16` | `Hicon_THROW_HAMMER` |
| `42` | Flashy Hurlhammer | `28` | `Throw` | `16` | `Hicon_SUPER_THROW_HAMMER` |
| `43` | Fire Hammer | `24` | `Fire` | `16` | `Hicon_FIRE_HAMMER` |
| `44` | Ice Hammer | `24` | `Ice` | `16` | `Hicon_ICE_HAMMER` |

### Accessories (`item_id` 61–80, `ItemIcon.bntx.zst`)

| ID | Name | `ItemIcon` Texture |
| :--- | :--- | :--- |
| `61`–`63` | Time Plus / Silver / Gold | `Cicon_PSV_Puzzle_TIME1..3` |
| `64`–`66` | Guard Plus / Silver / Gold | `Cicon_PSV_Battle_DAMAGE1..3` |
| `67`–`69` | Heart Plus / Silver / Gold | `Cicon_PSV_Battle_HP1..3` |
| `70` | Confetti Vacuum | `Cicon_PSV_Sub_PaperVacuum` |
| `71` | Petal Bag | `Cicon_PSV_Sub_FlowerShower` |
| `72` | Coin Step Counter | `Cicon_PSV_Sub_Pedometer` |
| `73` | Hidden Block Alert | `Cicon_PSV_Sub_HideBlockAlarm` |
| `74` | Toad Alert | `Cicon_PSV_Sub_KinopioAlarm` |
| `75` | Treasure Alert | `Cicon_PSV_Sub_TreasureAlarm` |
| `76` | Ally Tambourine | `Cicon_PSV_Sub_BattleParty` |
| `77` | Retro Soundbox | `Cicon_PSV_Sub_MarioSound` |
| `78`–`80` | Membership Card (Bronze/Silver/Gold) | `Cicon_PSV_Sub_MembersCard1..3` |

### Partners (`SheetStatus.bfres.zst`)

| Party ID | Character | `SheetStatus` Portrait |
| :--- | :--- | :--- |
| *(Story)* | Olivia | `Navi` (`160x200`) / `Navi_s` (`120x140`) |
| `P_KPAO` | Folded Bowser | `Party_KPAO` (`240x200`) |
| `P_BOME` | Bobby | `Party_BOM` (`240x200`) |
| `P_KURB` | Bone Goomba | `Party_KURB` (`200x230`) |
| `P_HEISOM` | Sombrero Guy | `Party_HEISOM` (`240x272`) |
| `P_KNPP` | Professor Toad | `Party_KNPP` (`280x280`) |
| `P_KNP` | Toad | `Party_KNP` (`210x280`) |
| `P_LUG` | Luigi | `Party_LUG` (`250x380`) |
| `P_GBN` | Spike | `Party_GBN` (`280x300`) |
| `P_KPAJ_Crown` / `P_KPAJ` | Bowser Jr. | `Party_KPAJ` (`360x480`) |
| `P_KMP` | Kamek | `Party_KMP` (`280x340`) |
| `P_KPA` | Bowser | `P_KPA` (`540x500`) |

---

## 5. RomFS Archives & Texture Formats

| RomFS Path | Container / Compression | Notes |
| :--- | :--- | :--- |
| `data/data_item.elf.zst` | Zstd-compressed ELF64 | `s_itemData` stride `208` (`0xD0`) bytes; `.rela.data` `+0x48` = MSBT label, `+0x60` = `ItemIcon` texture name |
| `data/data_search_knp.elf.zst` | Zstd-compressed ELF64 | Toad search table (`stride = 0x40`); maps `GS_SearchKNP_Phase_<id>` to map/zone |
| `msg/<Lang>/glossary.msbt` | `MsgStdBn` UTF-16LE | Weapon, accessory, enemy, and character names (`US_English`, `US_English_Final`, `EU_English`) |
| `msg/<Lang>/item.msbt` | `MsgStdBn` UTF-16LE | Collectible, key item, and `ItemHelp_*` descriptions |
| `ui/ItemIcon.bntx.zst` | Zstd-compressed `BNTX` | `203` textures (`128x128` / `160x160`), Tegra block-linear, `BC7` (`0x2006`) / `BC1` (`0x1a06`) |
| `ui/menu/SheetStatus.bfres.zst` | Zstd-compressed `FRES` (`BNTX`) | `44` textures: Partner portraits, `Icon_KNP_Point` (`104x104`), `TapeW1..5` (`450x450`), `Clear_Star_01..05` |
| `ui/menu/SheetMap.bfres.zst` | Zstd-compressed `FRES` (`BNTX`) | `3` textures (`Announce`, `TopBar`, `UnderBar`) |
| `ui/cmn/Coin.bfres.zst` | Zstd-compressed `FRES` (`BNTX`) | `2` textures (`Coin` `136x96`, `coinbg`) |
| `ui/cmn/HP.bfres.zst` | Zstd-compressed `FRES` (`BNTX`) | `3` textures (`Slash`, `HPBG`, `lg_UI_Cmn_HP_Hp`) |
| `ui/cmn/SpeakerIcon.bfres.zst` | Zstd-compressed `FRES` (`BNTX`) | Dialogue speaker portraits |
