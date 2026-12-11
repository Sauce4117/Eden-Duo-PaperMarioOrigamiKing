// SPDX-License-Identifier: GPL-3.0-or-later

// Paper Mario: The Origami King (1.0.1, update v65536) native DSMod module.
// Phase 2: Live hash-table collectible scanner ([main+0x184A080]) + RomFS
// Search-KNP table loader (data/data_search_knp.elf.zst) publishing global,
// per-region, and per-zone Toads / Holes / ? Blocks / Treasures progress.

#include "core/mods/dsmod_module_abi.h"
#include "core/mods/dsmod_module_extensions.h"
#include "core/mods/modules/dsmod_module_sdk.h"
#include "msbt.h"
#include "tex_decode.h"
#include "bflyt.h"
#include "zstd.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {
using namespace dsmod_sdk::int_types;

constexpr u64 TitleId = UINT64_C(0x0100A3900C3E2000);

// 1.0.1 (update v65536) main build ID: E74395F066FD8CCB51EC17B39B3DA2C8CF520089
constexpr u8 BuildId[20]{
    0xE7, 0x43, 0x95, 0xF0, 0x66, 0xFD, 0x8C, 0xCB, 0x51, 0xEC,
    0x17, 0xB3, 0x9B, 0x3D, 0xA2, 0xC8, 0xCF, 0x52, 0x00, 0x89,
};

constexpr u64 PouchPtrMainOffset = 0x184A078ULL;
constexpr u64 SwitchMgrPtrMainOffset = 0x184A080ULL;
constexpr u64 BtlMgrPtrMainOffset = 0x184A0A0ULL;
constexpr u64 PouchMapNameOffset = 0x20ULL;
constexpr u64 PouchHpMaxOffset = 0x144ULL;
constexpr u64 PouchHammerIdxOffset = 0x14F8ULL;
constexpr u64 PouchBootsIdxOffset = 0x1508ULL;
constexpr u64 PouchAmuletIdxOffset = 0x1518ULL;
constexpr u64 PouchBagOffset = 0x1530ULL;
constexpr u64 BagEntryStride = 20ULL;
constexpr u64 BagUsedEnduranceOffset = 0x04ULL;
constexpr int MaxBagSlots = 128;
constexpr u64 PouchToadsTotalOffset = 0x2258ULL;

constexpr u64 ScanIntervalTicks = 60; // ~1 Hz at 60 Hz tick rate

constexpr int GlobalToadsMax = 416;
constexpr int GlobalHolesMax = 383;
constexpr int GlobalBlocksMax = 368;
constexpr int GlobalTreasuresMax = 120;

enum Cat : int {
    CatToads = 0,
    CatHoles = 1,
    CatBlocks = 2,
    CatTreasures = 3,
    CatCount = 4,
};

struct ZoneDef {
    const char* key;
    int region; // 1..6
    const char* code;
    int denom[CatCount]; // known 100% totals (toads filled from RomFS if available)
};

// Matches STREAMER_AREAS in scripts/build_manifest.py
constexpr ZoneDef kZones[] = {
    // W1 Red Streamer (0..6)
    {"w1c1", 1, "W1C1", {12, 25, 10, 3}},
    {"w1g1", 1, "W1G1", {18, 16, 9, 3}},
    {"w1c2", 1, "W1C2", {10, 5, 2, 1}},
    {"w1g2", 1, "W1G2", {21, 30, 7, 1}},
    {"w1g3", 1, "W1G3", {26, 19, 8, 5}},
    {"w1c3", 1, "W1C3", {15, 11, 12, 2}},
    {"w1c4", 1, "W1C4", {14, 3, 4, 0}},
    // W2 Blue Streamer (7..13)
    {"w2g1", 2, "W2G1", {28, 18, 5, 5}},
    {"w2c1", 2, "W2C1", {12, 15, 3, 4}},
    {"w2c2", 2, "W2C2", {11, 10, 13, 3}},
    {"w2c3", 2, "W2C3", {0, 8, 0, 0}},
    {"w2g2", 2, "W2G2", {53, 21, 9, 6}},
    {"w2c4", 2, "W2C4", {10, 2, 7, 1}},
    {"w2c5", 2, "W2C5", {1, 0, 0, 1}},
    // W3 Yellow Streamer (14..24)
    {"w3g1", 3, "W3G1", {0, 6, 0, 0}},
    {"w3c1", 3, "W3C1", {1, 1, 1, 2}},
    {"w3g3", 3, "W3G3", {43, 7, 9, 3}},
    {"w3g2", 3, "W3G2", {25, 11, 8, 0}},
    {"w3c2", 3, "W3C2", {0, 0, 0, 0}},
    {"w3_west", 3, "W3_WEST", {8, 3, 1, 0}},
    {"w3_east", 3, "W3_EAST", {8, 3, 0, 0}},
    {"w3_fwest", 3, "W3_FWEST", {5, 4, 0, 0}},
    {"w3_feast", 3, "W3_FEAST", {5, 5, 0, 1}},
    {"w3c3", 3, "W3C3", {0, 10, 16, 1}},
    {"w3c4", 3, "W3C4", {42, 21, 6, 1}},
    // W4 Purple Streamer (25..35)
    {"w4g1", 4, "W4G1", {22, 32, 183, 5}},
    {"w4c1", 4, "W4C1", {11, 20, 2, 3}},
    {"w4c2", 4, "W4C2", {0, 19, 10, 5}},
    {"w4_diam", 4, "W4_DIAM", {0, 0, 0, 0}},
    {"w4c3", 4, "W4C3", {0, 18, 5, 1}},
    {"w4_spade", 4, "W4_SPADE", {0, 0, 0, 0}},
    {"w4_club", 4, "W4_CLUB", {0, 0, 0, 0}},
    {"w4_moon", 4, "W4_MOON", {0, 0, 0, 0}},
    {"w4_mush", 4, "W4_MUSH", {0, 0, 0, 0}},
    {"w4_bone", 4, "W4_BONE", {0, 0, 0, 0}},
    {"w4_heart", 4, "W4_HEART", {0, 0, 0, 0}},
    // W5 Green Streamer (30..33)
    {"w5g1", 5, "W5G1", {19, 10, 7, 5}},
    {"w5c2", 5, "W5C2", {0, 11, 5, 4}},
    {"w5c1", 5, "W5C1", {0, 3, 2, 1}},
    {"w5c3", 5, "W5C3", {0, 16, 7, 2}},
    // W6 Final Area (34..35)
    {"w6c1", 6, "W6C1", {0, 0, 0, 0}},
    {"w6c2", 6, "W6C2", {0, 0, 0, 0}},
};

constexpr int kZoneCount = static_cast<int>(sizeof(kZones) / sizeof(kZones[0]));

int FindZoneByCode(std::string_view code) {
    for (int i = 0; i < kZoneCount; ++i) {
        if (code == kZones[i].code)
            return i;
    }
    return -1;
}

bool ContainsAsciiI(std::string_view hay, std::string_view needle) {
    if (needle.empty() || hay.size() < needle.size())
        return false;
    for (size_t i = 0; i + needle.size() <= hay.size(); ++i) {
        bool match = true;
        for (size_t j = 0; j < needle.size(); ++j) {
            const unsigned char a = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(hay[i + j])));
            const unsigned char b = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(needle[j])));
            if (a != b) {
                match = false;
                break;
            }
        }
        if (match)
            return true;
    }
    return false;
}

int MapStringToZone(std::string_view text) {
    // Find W<1..7><C|G><1..5> token anywhere in text
    for (size_t i = 0; i + 4 <= text.size(); ++i) {
        if (text[i] == 'W' && text[i + 1] >= '1' && text[i + 1] <= '7' &&
            (text[i + 2] == 'C' || text[i + 2] == 'G') && text[i + 3] >= '1' && text[i + 3] <= '9') {
            const std::string_view code = text.substr(i, 4);
            if (code == "W3G2") {
                if (ContainsAsciiI(text, "OasisLeft") || ContainsAsciiI(text, "KinopioTopSW"))
                    return FindZoneByCode("W3_WEST");
                if (ContainsAsciiI(text, "OasisRight") || ContainsAsciiI(text, "KinopioTopNE"))
                    return FindZoneByCode("W3_EAST");
                if (ContainsAsciiI(text, "RuinLeft"))
                    return FindZoneByCode("W3_FWEST");
                if (ContainsAsciiI(text, "RuinRight"))
                    return FindZoneByCode("W3_FEAST");
                return FindZoneByCode("W3G2");
            }
            if (code == "W4G1" && ContainsAsciiI(text, "Diamond"))
                return FindZoneByCode("W4_DIAM");
            if (code[1] == '7')
                return FindZoneByCode("W1G1");
            return FindZoneByCode(code);
        }
    }
    return -1;
}

int HexVal(char ch) {
    const unsigned char c = static_cast<unsigned char>(std::toupper(static_cast<unsigned char>(ch)));
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

struct ModuleState {
    bool logged_ready{false};
    bool romfs_loaded{false};
    bool has_scan{false};

    u64 last_scan_tick{0};
    u64 last_gs_size{0};
    u64 last_gf_size{0};
    u32 last_map_id4{0};

    std::unordered_map<std::string, int> knp_to_zone;
    std::array<int, kZoneCount> romfs_toads_denom{};

    // Cached scan outputs
    int toads_total{0};
    int global_found[CatCount]{};
    int region_pct[7][CatCount]{};
    int region_has[7][CatCount]{};
    int region_found[7][CatCount]{};
    int region_total[7][CatCount]{};
    int region_visited[7]{};
    int zone_pct[kZoneCount][CatCount]{};
    int zone_has[kZoneCount][CatCount]{};
    int zone_found[kZoneCount][CatCount]{};
    int zone_total[kZoneCount][CatCount]{};
    int zone_visited[kZoneCount]{};

    // Phase 3: RomFS item catalog, BNTX cache, and live equipment state
    std::mutex asset_mutex;
    std::vector<u8> item_icon_bntx;
    bool item_icon_tried{false};
    bool items_loaded{false};

    struct ItemMeta {
        std::string name;
        std::string icon;
    };
    std::vector<ItemMeta> items;

    struct EquipSlot {
        bool active{false};
        s32 item_id{-1};
        std::string name;
        std::string icon;
        std::string stats;
        std::string hits;
        bool at_risk{false};
        bool is_inf{false};
    };
    EquipSlot hammers[4]{};
    EquipSlot boots[4]{};
    EquipSlot amulets[6]{};

    // Phase 4: SheetStatus BFRES cache + live multi-member Party state
    std::vector<u8> sheet_status_bfres;
    bool sheet_status_tried{false};
    std::vector<u8> cmn_coin_bfres;
    bool cmn_coin_tried{false};
    std::vector<u8> cmn_hp_bfres;
    bool cmn_hp_tried{false};
    std::vector<u8> title_logo_bfres;
    bool title_logo_tried{false};
    std::unordered_map<std::string, std::string> glossary_partner_names;
    struct PartyMember {
        bool active{false};
        std::string name;
        std::string icon;
    };
    int party_count{0};
    PartyMember party[3]{};
    bool partner_logged{false};

    // Phase 5: Playable gate, story unlock flags, and companion settings
    std::string active_world;
    std::string active_map;
    bool is_playable{false};
    bool w0_playable{false};
    bool olivia_joined{false};
    bool map_unlocked{false};
    bool opt_show_unvisited{false};
    bool opt_spoiler_safe{true};
    bool opt_show_dmg{true};
    bool opt_standby_cutscenes{true};

    // Battle state & RomFS enemy catalog (data_btl.elf.zst s_unitData)
    struct BattleUnitDef {
        std::string id;
        std::string name;
        int base_hp{0};
        int atk{0};
        bool spiked{false};
        bool flying{false};
        bool is_boss{false};
        bool is_ally{false};
    };
    struct ActiveEnemyGroup {
        bool visible{false};
        std::string name;
        int count{0};
        std::string count_text;
        int hp{0};
        int hp_max{0};
        int unit_hp{0};
        int unit_hp_max{0};
        std::string hp_each_text;
        std::string hp_total_text;
        std::string hint;
        std::string counter{"Any Weapon"};
        int badge_kind{0}; // 0=normal, 1=spiked (Hammer/Iron Boots), 2=flying (Boots)
    };
    struct BattleUnitSlot {
        bool visible{false};
        bool targeted{false};
        std::string index_label;
        std::string hp_text;
        int cur_hp{0};
        int max_hp{0};
        int hp_pct{0};
        int hp_tier{0}; // 0=healthy (>50%), 1=injured (25-50%), 2=critical (<25%)
    };
    struct BattleSpeciesGroup {
        bool visible{false};
        std::string unit_id;
        std::string name;
        std::string icon;
        std::string monogram;
        int count{0};
        std::string count_text;
        int atk{0};
        std::string atk_text{"ATK --"};
        int trait_kind{0}; // 0=standard, 1=spiked, 2=flying, 3=boss/elemental
        std::string trait_tag;
        int unit_count{0};
        BattleUnitSlot units[12]{};
    };
    struct BattlePartnerSlot {
        std::string name;
        std::string status{"Active"};
    };
    bool btl_catalog_loaded{false};
    std::unordered_map<std::string, BattleUnitDef> btl_unit_defs;
    bool in_battle{false};
    int btl_enemy_count{0};
    int btl_wave_cur{0};
    int btl_wave_max{0};
    bool btl_lineup_active{false};
    bool btl_has_partner{false};
    int btl_partner_count{0};
    BattlePartnerSlot btl_partners[2]{};
    std::string btl_partner_name;
    std::string btl_phase{"Phase: Battle"};
    std::string btl_wave{"Wave --"};
    std::string btl_wave_text{"Wave --"};
    std::string btl_bonus{"--"};
    std::string btl_lineup_bonus{"Attack Bonus: 1.0x"};
    ActiveEnemyGroup btl_enemies[4]{};
    int btl_group_count{0};
    BattleSpeciesGroup btl_groups[6]{};

    // Phase 3D: Region map BFRES LRU cache & live map selection/marker state
    struct BfresCacheEntry {
        std::string sheet;
        std::vector<u8> bytes;
        u64 last_use{0};
    };
    static constexpr size_t kMapBfresCacheCap = 5;
    std::vector<BfresCacheEntry> map_bfres_cache;
    u64 map_cache_seq{0};
    int map_selected_region{0}; // 0 = auto-follow Mario's current region, 1..6 = manual preview
    int map_selected_zone{-1};  // -1 = auto-select current/first visited zone in active_region
    int map_zoom_idx{0};        // 0 = 1.0x (Fit), 1 = 1.5x, 2 = 2.0x
    bool map_follow{false};     // Follow mode: 1.75x+ centered on live/selected pin
    int prog_selected_region{0}; // 0 = auto-follow Mario's current region, 1..6 = manual tab
    std::string cached_comp_sheet;
    tok::tex::Image cached_comp_img;
    struct ZoneCoordOverride {
        bool valid{false};
        double x{0.5};
        double y{0.5};
    };
    ZoneCoordOverride bfres_zone_pos[kZoneCount]{};
    bool opt_speed_boost{false};
    bool logged_speed_boost{false};

    // Cheats tab state (all toggles default to Off)
    int cheat_speed{0}; // 0=Off, 1=1.5x, 2=2x, 3=4x
    bool speed_needs_restore{false};
    bool cheat_star{false};
    bool star_needs_restore{false};
    bool cheat_inf_hp{false};
    bool cheat_inf_confetti{false};
    bool cheat_weak_enemies{false};
    bool cheat_actions5{false};
    bool cheat_inf_durability{false};

    s32 cur_hp_max{0};
    s32 session_start_hp_max{0};
    s32 pending_hp_max_target{0};
    s32 pending_hp_max_delta{0};
};

bool ReadRomfsFile(const EdenDsmodHostApi& host, const char* path, size_t max_bytes,
                   std::vector<u8>& out) {
    if (!host.read_romfs || !path)
        return false;
    const size_t sz = host.read_romfs(host.userdata, path, 0, nullptr, 0);
    if (sz == 0 || sz > max_bytes)
        return false;
    out.resize(sz);
    if (host.read_romfs(host.userdata, path, 0, out.data(), sz) != sz) {
        out.clear();
        return false;
    }
    return true;
}

bool ReadZstdRomfs(const EdenDsmodHostApi& host, const char* path, size_t max_comp, size_t max_raw,
                   std::vector<u8>& out) {
    std::vector<u8> comp;
    if (!ReadRomfsFile(host, path, max_comp, comp))
        return false;
    const unsigned long long dsz = ZSTD_getFrameContentSize(comp.data(), comp.size());
    if (dsz == ZSTD_CONTENTSIZE_ERROR)
        return false;
    if (dsz != ZSTD_CONTENTSIZE_UNKNOWN) {
        if (dsz > max_raw)
            return false;
        out.resize(static_cast<size_t>(dsz));
        const size_t got = ZSTD_decompress(out.data(), out.size(), comp.data(), comp.size());
        if (ZSTD_isError(got) || got != out.size()) {
            out.clear();
            return false;
        }
        return true;
    }
    ZSTD_DStream* ds = ZSTD_createDStream();
    if (!ds)
        return false;
    ZSTD_initDStream(ds);
    ZSTD_inBuffer zin{comp.data(), comp.size(), 0};
    out.clear();
    std::vector<u8> chunk(256 * 1024);
    bool ok = true;
    while (zin.pos < zin.size) {
        ZSTD_outBuffer zout{chunk.data(), chunk.size(), 0};
        const size_t ret = ZSTD_decompressStream(ds, &zout, &zin);
        if (ZSTD_isError(ret) || out.size() + zout.pos > max_raw) {
            ok = false;
            break;
        }
        out.insert(out.end(), chunk.data(), chunk.data() + zout.pos);
        if (ret == 0)
            break;
    }
    ZSTD_freeDStream(ds);
    if (!ok || out.empty()) {
        out.clear();
        return false;
    }
    return true;
}

void TryLoadItemCatalog(ModuleState& st, const EdenDsmodHostApi& host) {
    if (st.items_loaded || !host.read_romfs)
        return;

    auto load_msbt = [&](const char* filename, tok::msbt::Msbt& out) -> bool {
        static constexpr const char* kLangs[] = {"US_English", "US_English_Final", "EU_English"};
        char mpath[96]{};
        for (const char* lang : kLangs) {
            std::snprintf(mpath, sizeof(mpath), "msg/%s/%s", lang, filename);
            std::vector<u8> mbuf;
            if (ReadRomfsFile(host, mpath, 4 * 1024 * 1024, mbuf) && out.Parse(mbuf)) {
                return true;
            }
        }
        return false;
    };

    tok::msbt::Msbt glossary_msbt;
    tok::msbt::Msbt item_msbt;
    const bool has_glossary = load_msbt("glossary.msbt", glossary_msbt);
    const bool has_item = load_msbt("item.msbt", item_msbt);
    if (!has_glossary && !has_item)
        return;

    if (has_glossary) {
        static constexpr const char* kPartnerMsbtLabels[] = {
            "Name_BDY", "Name_KPA", "Name_KPAJ", "Name_KMK", "Name_BOM",
            "Name_KURB", "Name_HEISOM", "Name_KNP", "Name_LUG", "Name_GBN",
        };
        for (const char* lbl : kPartnerMsbtLabels) {
            std::string txt = glossary_msbt.Text(lbl);
            if (!txt.empty())
                st.glossary_partner_names[lbl] = std::move(txt);
        }
    }
    if (host.log) {
        static constexpr const char* kExtraSheets[] = {
            "ui/menu/SheetPause.bfres.zst",
            "ui/menu/SheetMapWorld.bfres.zst",
            "ui/menu/SheetMuseum.bfres.zst",
            "ui/menu/SheetSave.bfres.zst",
            "ui/menu/SheetOption.bfres.zst",
        };
        for (const char* sp : kExtraSheets) {
            std::vector<u8> raw_s;
            if (ReadZstdRomfs(host, sp, 8 * 1024 * 1024, 16 * 1024 * 1024, raw_s)) {
                for (size_t i = 0; i + 0x40 <= raw_s.size(); i += 4) {
                    if (std::memcmp(raw_s.data() + i, "BNTX", 4) == 0) {
                        const u8* b = raw_s.data() + i;
                        const size_t bsz = raw_s.size() - i;
                        const u32 cnt = dsmod_sdk::Le32(b + 0x24);
                        const u64 arr = dsmod_sdk::Le64(b + 0x28);
                        char msg[256]{};
                        std::snprintf(msg, sizeof(msg), "OrigamiKing probe %s: %u textures", sp, cnt);
                        host.log(host.userdata, EDEN_DSMOD_LOG_INFO, msg);
                        for (u32 k = 0; k < cnt && k < 60 && arr + (k + 1) * 8 <= bsz; ++k) {
                            const u64 br = dsmod_sdk::Le64(b + arr + k * 8);
                            if (br + 0x70 > bsz) continue;
                            const u64 np = dsmod_sdk::Le64(b + br + 0x60);
                            if (np + 2 > bsz) continue;
                            const u16 nl = dsmod_sdk::Le16(b + np);
                            if (np + 2 + nl <= bsz) {
                                std::snprintf(msg, sizeof(msg), "  tex: %.*s", (int)nl,
                                              reinterpret_cast<const char*>(b + np + 2));
                                host.log(host.userdata, EDEN_DSMOD_LOG_INFO, msg);
                            }
                        }
                        break;
                    }
                }
            }
        }
    }

    std::vector<u8> raw;
    if (!ReadZstdRomfs(host, "data/data_item.elf.zst", 4 * 1024 * 1024, 8 * 1024 * 1024, raw) ||
        raw.size() < 64) {
        return;
    }
    if (raw[0] != 0x7F || raw[1] != 'E' || raw[2] != 'L' || raw[3] != 'F')
        return;

    const u64 shoff = dsmod_sdk::Le64(raw.data() + 0x28);
    const u16 shent = dsmod_sdk::Le16(raw.data() + 0x3A);
    const u16 shnum = dsmod_sdk::Le16(raw.data() + 0x3C);
    const u16 shstr = dsmod_sdk::Le16(raw.data() + 0x3E);
    if (shoff + static_cast<u64>(shnum) * shent > raw.size() || shstr >= shnum)
        return;

    const u64 shstr_off = dsmod_sdk::Le64(raw.data() + shoff + shstr * shent + 0x18);
    const u64 shstr_sz = dsmod_sdk::Le64(raw.data() + shoff + shstr * shent + 0x20);
    u64 ro_off = 0, str1_off = 0, str1_sz = 0, data_sz = 0, rela_off = 0, rela_sz = 0;

    for (u16 s = 0; s < shnum; ++s) {
        const u8* sh = raw.data() + shoff + s * shent;
        const u32 nm = dsmod_sdk::Le32(sh + 0x00);
        const u32 tp = dsmod_sdk::Le32(sh + 0x04);
        const u64 off = dsmod_sdk::Le64(sh + 0x18);
        const u64 ssz = dsmod_sdk::Le64(sh + 0x20);
        if (shstr_off + nm >= raw.size() || nm >= shstr_sz)
            continue;
        const char* sname = reinterpret_cast<const char*>(raw.data() + shstr_off + nm);
        if (std::strcmp(sname, ".rodata") == 0)
            ro_off = off;
        else if (std::strcmp(sname, ".rodata.str1.1") == 0) {
            str1_off = off;
            str1_sz = ssz;
        } else if (std::strcmp(sname, ".data") == 0)
            data_sz = ssz;
        else if (tp == 4 && std::strcmp(sname, ".rela.data") == 0) {
            rela_off = off;
            rela_sz = ssz;
        }
    }

    if (!ro_off || !str1_off || !rela_off || ro_off + 4 > raw.size() ||
        rela_off + rela_sz > raw.size()) {
        return;
    }

    const u32 num = dsmod_sdk::Le32(raw.data() + ro_off);
    constexpr u64 Stride = 208;
    if (num == 0 || static_cast<u64>(num) * Stride > data_sz)
        return;

    st.items.assign(num, {});
    for (u64 e = 0; e + 24 <= rela_sz; e += 24) {
        const u64 r_off = dsmod_sdk::Le64(raw.data() + rela_off + e);
        const u64 r_add = dsmod_sdk::Le64(raw.data() + rela_off + e + 16);
        const u64 idx = r_off / Stride;
        const u64 fld = r_off % Stride;
        if (idx >= num || r_add >= str1_sz || str1_off + r_add >= raw.size())
            continue;
        const char* s = reinterpret_cast<const char*>(raw.data() + str1_off + r_add);
        if (fld == 0x48) {
            std::string txt = has_glossary ? glossary_msbt.Text(s) : std::string{};
            if (txt.empty() && has_item)
                txt = item_msbt.Text(s);
            if (!txt.empty())
                st.items[idx].name = std::move(txt);
        } else if (fld == 0x60) {
            st.items[idx].icon = s;
        }
    }
    st.items_loaded = true;
}

struct WeaponSpec {
    int base_dmg;
    const char* trait;
    int base_hits; // 0 = infinite
};

WeaponSpec LookupWeaponSpec(s32 item_id, std::string_view name, bool is_hammer) {
    switch (item_id) {
    case 27: return {8, "Line", 0};
    case 28: return {14, "2x2", 0};
    case 29: return {12, "Line", 32};
    case 30: return {15, "Line", 32};
    case 31: return {18, "Line", 32};
    case 32: return {14, "Coins", 32};
    case 33: return {10, "Spikes", 24};
    case 34: return {14, "Spikes", 24};
    case 35: return {17, "Spikes", 24};
    case 36: return {20, "Spikes", 24};
    case 37: return {22, "2x2", 32};
    case 38: return {27, "2x2", 32};
    case 39: return {34, "2x2", 32};
    case 40: return {26, "Coins", 32};
    case 41: return {20, "Throw", 16};
    case 42: return {28, "Throw", 16};
    case 43: return {24, "Fire", 16};
    case 44: return {24, "Ice", 16};
    default: break;
    }

    const char* trait = is_hammer ? "2x2" : "Line";
    if (ContainsAsciiI(name, "Fire") || ContainsAsciiI(name, "Blaze"))
        trait = "Fire";
    else if (ContainsAsciiI(name, "Ice") || ContainsAsciiI(name, "Chill"))
        trait = "Ice";
    else if (ContainsAsciiI(name, "Iron") || ContainsAsciiI(name, "Steel"))
        trait = "Spikes";
    else if (ContainsAsciiI(name, "Gold"))
        trait = "Coins";
    else if (ContainsAsciiI(name, "Hurl"))
        trait = "Throw";

    int base_hits = is_hammer ? 32 : 32;
    if (ContainsAsciiI(name, "Iron") || ContainsAsciiI(name, "Steel"))
        base_hits = 24;
    else if (ContainsAsciiI(name, "Hurl") || ContainsAsciiI(name, "Fire") ||
             ContainsAsciiI(name, "Blaze") || ContainsAsciiI(name, "Ice") ||
             ContainsAsciiI(name, "Chill"))
        base_hits = 16;
    else if (ContainsAsciiI(name, "Infini"))
        base_hits = 0;

    return {0, trait, base_hits};
}

void ReadEquipArray(const ModuleState& st, const EdenDsmodHostApi& host, u64 pouch_ptr,
                    u64 idx_offset, ModuleState::EquipSlot* slots, int count, bool is_weapon,
                    bool is_hammer, s32 hp_max) {
    s32 bag_idxs[8]{};
    if (count <= 0 || count > 8)
        return;
    if (!dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
            host, pouch_ptr + idx_offset, bag_idxs, static_cast<size_t>(count) * sizeof(s32))) {
        return;
    }
    const int hp_bonus = std::min(8, std::max(0, static_cast<int>(hp_max)) / 20);
    for (int i = 0; i < count; ++i) {
        const s32 bag_idx = bag_idxs[i];
        s32 item_id = -1;
        s32 used_endurance = 0;
        if (bag_idx >= 0 && bag_idx < MaxBagSlots) {
            const u64 entry_addr =
                pouch_ptr + PouchBagOffset + static_cast<u64>(bag_idx) * BagEntryStride;
            dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, entry_addr, &item_id,
                                                                     sizeof(item_id));
            if (is_weapon && item_id >= 0) {
                dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                    host, entry_addr + BagUsedEnduranceOffset, &used_endurance,
                    sizeof(used_endurance));
                if (used_endurance < 0)
                    used_endurance = 0;
            }
        }
        if (item_id >= 0) {
            slots[i].active = true;
            slots[i].item_id = item_id;
            if (st.items_loaded && static_cast<size_t>(item_id) < st.items.size()) {
                slots[i].name = st.items[item_id].name;
                slots[i].icon = st.items[item_id].icon;
            } else {
                slots[i].name.clear();
                slots[i].icon.clear();
            }
            if (is_weapon) {
                const WeaponSpec spec = LookupWeaponSpec(item_id, slots[i].name, is_hammer);
                char buf[64]{};
                if (!st.opt_show_dmg) {
                    std::snprintf(buf, sizeof(buf), "%s", spec.trait);
                } else if (spec.base_dmg > 0) {
                    std::snprintf(buf, sizeof(buf), "DMG %d | %s",
                                  spec.base_dmg + hp_bonus, spec.trait);
                } else {
                    std::snprintf(buf, sizeof(buf), "-- | %s", spec.trait);
                }
                slots[i].stats = buf;
                if (spec.base_hits == 0) {
                    slots[i].hits = "Infinite";
                    slots[i].is_inf = true;
                    slots[i].at_risk = false;
                } else if (used_endurance >= spec.base_hits) {
                    slots[i].hits = "At risk";
                    slots[i].is_inf = false;
                    slots[i].at_risk = true;
                } else {
                    std::snprintf(buf, sizeof(buf), "%d hits", spec.base_hits - used_endurance);
                    slots[i].hits = buf;
                    slots[i].is_inf = false;
                    slots[i].at_risk = false;
                }
            } else {
                slots[i].stats.clear();
                slots[i].hits.clear();
                slots[i].is_inf = false;
                slots[i].at_risk = false;
            }
        } else {
            slots[i].active = false;
            slots[i].item_id = -1;
            slots[i].name.clear();
            slots[i].icon.clear();
            slots[i].stats.clear();
            slots[i].hits.clear();
            slots[i].is_inf = false;
            slots[i].at_risk = false;
        }
    }
}

void ReadEquipment(ModuleState& st, const EdenDsmodHostApi& host, u64 pouch_ptr) {
    s32 hp_max = 50;
    dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, pouch_ptr + PouchHpMaxOffset,
                                                             &hp_max, sizeof(hp_max));
    ReadEquipArray(st, host, pouch_ptr, PouchHammerIdxOffset, st.hammers, 4, true, true, hp_max);
    ReadEquipArray(st, host, pouch_ptr, PouchBootsIdxOffset, st.boots, 4, true, false, hp_max);
    ReadEquipArray(st, host, pouch_ptr, PouchAmuletIdxOffset, st.amulets, 6, false, false, hp_max);
}

void ReadPartner(ModuleState& st, const EdenDsmodHostApi& host, u64 pouch_ptr) {
    struct PartnerDef {
        const char* id;
        const char* msbt_label;
        const char* fallback_name;
        const char* tex;
    };
    static constexpr PartnerDef kPartners[] = {
        {"P_KPAO", "Name_KPA", "Folded Bowser", "Party_KPAO"},
        {"P_BOME", "Name_BOM", "Bobby", "Party_BOM"},
        {"P_KURB", "Name_KURB", "Bone Goomba", "Party_KURB"},
        {"P_HEISOM", "Name_HEISOM", "Sombrero Guy", "Party_HEISOM"},
        {"P_KNPP", "Name_KNP", "Professor Toad", "Party_KNPP"},
        {"P_KNP", "Name_KNP", "Toad", "Party_KNP"},
        {"P_LUG", "Name_LUG", "Luigi", "Party_LUG"},
        {"P_GBN", "Name_GBN", "Spike", "Party_GBN"},
        {"P_KPAJ_Crown", "Name_KPAJ", "Bowser Jr.", "Party_KPAJ"},
        {"P_KPAJ", "Name_KPAJ", "Bowser Jr.", "Party_KPAJ"},
        {"P_KMP", "Name_KMK", "Kamek", "Party_KMP"},
        {"P_KPA", "Name_KPA", "Bowser", "P_KPA"},
    };

    std::vector<std::string> found_ids;
    auto try_add_id = [&](std::string_view cand) {
        for (const auto& pd : kPartners) {
            if (cand == pd.id) {
                for (const auto& ex : found_ids) {
                    if (ex == cand)
                        return;
                }
                if (found_ids.size() < 3)
                    found_ids.emplace_back(cand);
                return;
            }
        }
    };

    std::array<char, 0x400> buf{};
    if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
            host, pouch_ptr + 0x1F00ULL, buf.data(), buf.size())) {
        for (size_t i = 0; i + 4 < buf.size(); ++i) {
            if (buf[i] == 'P' && buf[i + 1] == '_' && buf[i + 2] >= 'A' && buf[i + 2] <= 'Z') {
                size_t len = 0;
                while (i + len < buf.size() && len < 24 && buf[i + len] != '\0')
                    ++len;
                try_add_id(std::string_view(buf.data() + i, len));
            }
        }
        // Check 1-level and 2-level pointers in Pouch+0x1F00..0x2300 for sead::PtrArray / std::string
        for (size_t i = 0; i + 8 <= buf.size() && found_ids.size() < 3; i += 8) {
            const u64 p1 = dsmod_sdk::Le64(reinterpret_cast<const u8*>(buf.data() + i));
            if (p1 <= 0x10000000ULL || p1 >= 0x1000000000ULL || (p1 & 3) != 0)
                continue;
            u64 sub[8]{};
            if (!dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, p1, sub, sizeof(sub)))
                continue;
            const char* s1 = reinterpret_cast<const char*>(sub);
            if (s1[0] == 'P' && s1[1] == '_' && s1[2] >= 'A' && s1[2] <= 'Z') {
                size_t len = 0;
                while (len < 24 && s1[len] != '\0')
                    ++len;
                try_add_id(std::string_view(s1, len));
            }
            for (int j = 0; j < 8; ++j) {
                const u64 p2 = sub[j];
                if (p2 <= 0x10000000ULL || p2 >= 0x1000000000ULL || (p2 & 3) != 0)
                    continue;
                char s2[32]{};
                if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, p2, s2, 24)) {
                    s2[24] = '\0';
                    if (s2[0] == 'P' && s2[1] == '_' && s2[2] >= 'A' && s2[2] <= 'Z') {
                        try_add_id(std::string_view(s2));
                    }
                }
            }
        }
    }

    st.party_count = 0;
    for (int i = 0; i < 3; ++i) {
        st.party[i].active = false;
        st.party[i].name.clear();
        st.party[i].icon.clear();
    }

    auto resolve_name = [&](const char* msbt_label, const char* fallback, const char* id) -> std::string {
        if (id && (std::strcmp(id, "P_BOME") == 0 || std::strcmp(id, "P_KNPP") == 0 ||
                   std::strcmp(id, "P_KPAO") == 0)) {
            return fallback;
        }
        if (auto it = st.glossary_partner_names.find(msbt_label);
            it != st.glossary_partner_names.end() && !it->second.empty()) {
            return it->second;
        }
        return fallback;
    };

    const bool olivia_visible =
        st.olivia_joined || (!st.opt_spoiler_safe && !st.active_world.empty()) ||
        (!st.active_world.empty() && st.active_world != "W0");
    if (olivia_visible) {
        st.party[st.party_count].active = true;
        st.party[st.party_count].name = resolve_name("Name_BDY", "Olivia", nullptr);
        st.party[st.party_count].icon = "module:tok:status/Navi";
        ++st.party_count;
    }

    for (const auto& fid : found_ids) {
        if (st.party_count >= 3)
            break;
        for (const auto& pd : kPartners) {
            if (fid == pd.id) {
                st.party[st.party_count].active = true;
                st.party[st.party_count].name = resolve_name(pd.msbt_label, pd.fallback_name, pd.id);
                st.party[st.party_count].icon = std::string("module:tok:status/") + pd.tex;
                ++st.party_count;
                break;
            }
        }
    }
}

void TryLoadRomfsKnp(ModuleState& st, const EdenDsmodHostApi& host) {
    if (st.romfs_loaded || !host.read_romfs)
        return;

    if (!st.btl_catalog_loaded) {
        st.btl_catalog_loaded = true;
        tok::msbt::Msbt glossary_msbt;
        static constexpr const char* kLangs[] = {"US_English", "US_English_Final", "EU_English"};
        bool has_glossary = false;
        for (const char* lang : kLangs) {
            char mpath[96]{};
            std::snprintf(mpath, sizeof(mpath), "msg/%s/glossary.msbt", lang);
            std::vector<u8> mbuf;
            if (ReadRomfsFile(host, mpath, 4 * 1024 * 1024, mbuf) && glossary_msbt.Parse(mbuf)) {
                has_glossary = true;
                break;
            }
        }
        std::vector<u8> btl_raw;
        if (ReadZstdRomfs(host, "data/data_btl.elf.zst", 8 * 1024 * 1024, 32 * 1024 * 1024, btl_raw) &&
            btl_raw.size() >= 64) {
            const u64 shoff = dsmod_sdk::Le64(btl_raw.data() + 0x28);
            const u16 shentsize = dsmod_sdk::Le16(btl_raw.data() + 0x3A);
            const u16 shnum = dsmod_sdk::Le16(btl_raw.data() + 0x3C);
            const u16 shstrndx = dsmod_sdk::Le16(btl_raw.data() + 0x3E);
            u64 str1_off = 0, str1_sz = 0, data_off = 0, data_sz = 0, rela_off = 0, rela_sz = 0;
            if (shoff && shentsize >= 64 && shstrndx < shnum &&
                shoff + static_cast<u64>(shnum) * shentsize <= btl_raw.size()) {
                const u64 shstr_off = dsmod_sdk::Le64(btl_raw.data() + shoff + shstrndx * shentsize + 0x18);
                const u64 shstr_sz = dsmod_sdk::Le64(btl_raw.data() + shoff + shstrndx * shentsize + 0x20);
                for (u16 i = 0; i < shnum; ++i) {
                    const u8* sh = btl_raw.data() + shoff + i * shentsize;
                    const u32 nm = dsmod_sdk::Le32(sh + 0x00);
                    const char* sn = (nm < shstr_sz && shstr_off + nm < btl_raw.size())
                                         ? reinterpret_cast<const char*>(btl_raw.data() + shstr_off + nm)
                                         : "";
                    const u64 soff = dsmod_sdk::Le64(sh + 0x18);
                    const u64 ssz = dsmod_sdk::Le64(sh + 0x20);
                    if (std::strcmp(sn, ".rodata.str1.1") == 0) {
                        str1_off = soff;
                        str1_sz = ssz;
                    } else if (std::strcmp(sn, ".data") == 0) {
                        data_off = soff;
                        data_sz = ssz;
                    } else if (std::strcmp(sn, ".rela.data") == 0) {
                        rela_off = soff;
                        rela_sz = ssz;
                    }
                }
            }
            constexpr u64 kUnitDataOff = 0x21630ULL;
            constexpr u64 kUnitStride = 0x260ULL;
            constexpr int kUnitCount = 162;
            if (data_off && rela_off && str1_off &&
                kUnitDataOff + static_cast<u64>(kUnitCount) * kUnitStride <= data_sz) {
                std::unordered_map<u64, std::string> ptr_str;
                for (u64 off = 0; off + 24 <= rela_sz; off += 24) {
                    const u64 r_off = dsmod_sdk::Le64(btl_raw.data() + rela_off + off);
                    const u64 r_info = dsmod_sdk::Le64(btl_raw.data() + rela_off + off + 8);
                    const s64 r_add = static_cast<s64>(dsmod_sdk::Le64(btl_raw.data() + rela_off + off + 16));
                    if (r_off >= kUnitDataOff &&
                        r_off < kUnitDataOff + static_cast<u64>(kUnitCount) * kUnitStride &&
                        (r_info & 0xFFFFFFFFu) == 0x101) {
                        if (r_add >= 0 && static_cast<u64>(r_add) < str1_sz) {
                            ptr_str[r_off] = reinterpret_cast<const char*>(btl_raw.data() + str1_off + r_add);
                        }
                    }
                }
                for (int idx = 0; idx < kUnitCount; ++idx) {
                    const u64 base = kUnitDataOff + static_cast<u64>(idx) * kUnitStride;
                    auto it_id = ptr_str.find(base);
                    if (it_id == ptr_str.end() || it_id->second.empty())
                        continue;
                    ModuleState::BattleUnitDef def;
                    def.id = it_id->second;
                    auto it_msbt = ptr_str.find(base + 0x20);
                    if (has_glossary && it_msbt != ptr_str.end() && !it_msbt->second.empty()) {
                        def.name = glossary_msbt.Text(it_msbt->second);
                    }
                    if (def.name.empty())
                        def.name = def.id;
                    def.base_hp = static_cast<int>(dsmod_sdk::Le32(btl_raw.data() + data_off + base + 0x30));
                    const u32 flags = dsmod_sdk::Le32(btl_raw.data() + data_off + base + 0x34);
                    def.spiked = (flags & 0x1000u) != 0;
                    def.flying = (flags & 0x0040u) != 0;
                    const u32 raw_atk = dsmod_sdk::Le32(btl_raw.data() + data_off + base + 0x38);
                    if (raw_atk > 0 && raw_atk < 200) {
                        def.atk = static_cast<int>(raw_atk);
                    } else {
                        // Fallback base Attack lookup for Origami King enemies
                        struct AtkFallback { const char* id; int atk; };
                        static constexpr AtkFallback kAtkTable[] = {
                            {"KUR", 2}, {"KURA", 2}, {"KURS", 3}, {"KURI", 4}, {"MKUR", 4},
                            {"HEI", 3}, {"HEIR", 3}, {"HEIB", 4}, {"HEIY", 4}, {"HEIG", 4},
                            {"HEISOM", 5}, {"THEI", 4}, {"AHEI", 5},
                            {"NOK", 6}, {"NOKR", 8}, {"PAT", 6}, {"PATR", 8},
                            {"KAR", 5}, {"KARS", 7}, {"KRS", 4}, {"KRB", 6},
                            {"MET", 5}, {"TMET", 6}, {"TOG", 6}, {"PTOG", 8},
                            {"BOM", 4}, {"HBM", 8}, {"CHOR", 5}, {"PUK", 5},
                            {"SAM", 7}, {"GESS", 6}, {"WAN", 10}, {"KKP", 8},
                            {"BSN", 8}, {"BRS", 10}, {"JUG", 7}, {"SNF", 4},
                            {"GAB", 5}, {"POO", 6}, {"KMK", 8}, {"HMK", 8},
                        };
                        for (const auto& e : kAtkTable) {
                            if (def.id == e.id) {
                                def.atk = e.atk;
                                break;
                            }
                        }
                        if (def.atk == 0 && def.base_hp > 1) {
                            // Sensible proportional fallback from base_hp when not in table
                            def.atk = std::clamp(def.base_hp / 3, 2, 24);
                        }
                    }
                    const auto it_path = ptr_str.find(base + 0x60);
                    const std::string_view mpath =
                        (it_path != ptr_str.end()) ? std::string_view(it_path->second) : std::string_view{};
                    def.is_boss = (mpath.rfind("boss/", 0) == 0 || def.id.rfind("BOSS", 0) == 0);
                    def.is_ally = (def.id.rfind("MAR", 0) == 0 || def.id.rfind("BDY", 0) == 0 ||
                                   def.id.rfind("ORI", 0) == 0 || def.id.rfind("OLV", 0) == 0 ||
                                   def.id == "KINOPIO" || def.id == "BOM" || def.id == "KNP" ||
                                   def.id == "KPAJ" || def.id == "KMK" || def.id == "KPA" ||
                                   mpath.rfind("player/", 0) == 0 || mpath.rfind("npc/", 0) == 0);
                    st.btl_unit_defs[def.id] = std::move(def);
                }
                if (host.log && !st.btl_unit_defs.empty()) {
                    char bmsg[128]{};
                    std::snprintf(bmsg, sizeof(bmsg),
                                  "OrigamiKing native module: loaded %zu battle unit definitions",
                                  st.btl_unit_defs.size());
                    host.log(host.userdata, EDEN_DSMOD_LOG_INFO, bmsg);
                }
            }
        }
    }

    const char* path = "data/data_search_knp.elf.zst";
    const size_t comp_sz = host.read_romfs(host.userdata, path, 0, nullptr, 0);
    if (comp_sz == 0 || comp_sz > 4 * 1024 * 1024)
        return;

    std::vector<u8> comp(comp_sz);
    if (host.read_romfs(host.userdata, path, 0, comp.data(), comp_sz) != comp_sz)
        return;

    const unsigned long long dsz = ZSTD_getFrameContentSize(comp.data(), comp_sz);
    if (dsz == ZSTD_CONTENTSIZE_ERROR || dsz == ZSTD_CONTENTSIZE_UNKNOWN || dsz > 8 * 1024 * 1024)
        return;

    std::vector<u8> raw(static_cast<size_t>(dsz));
    const size_t got = ZSTD_decompress(raw.data(), raw.size(), comp.data(), comp.size());
    if (ZSTD_isError(got) || got < 64)
        return;

    if (raw[0] != 0x7F || raw[1] != 'E' || raw[2] != 'L' || raw[3] != 'F')
        return;

    const u64 shoff = dsmod_sdk::Le64(raw.data() + 0x28);
    const u16 shent = dsmod_sdk::Le16(raw.data() + 0x3A);
    const u16 shnum = dsmod_sdk::Le16(raw.data() + 0x3C);
    const u16 shstr = dsmod_sdk::Le16(raw.data() + 0x3E);
    if (shoff + static_cast<u64>(shnum) * shent > raw.size() || shstr >= shnum)
        return;

    const u64 shstr_off = dsmod_sdk::Le64(raw.data() + shoff + shstr * shent + 0x18);
    const u64 shstr_sz = dsmod_sdk::Le64(raw.data() + shoff + shstr * shent + 0x20);
    u64 ro_off = 0, str1_off = 0, str1_sz = 0, data_sz = 0, rela_off = 0, rela_sz = 0;

    for (u16 s = 0; s < shnum; ++s) {
        const u8* sh = raw.data() + shoff + s * shent;
        const u32 nm = dsmod_sdk::Le32(sh + 0x00);
        const u32 tp = dsmod_sdk::Le32(sh + 0x04);
        const u64 off = dsmod_sdk::Le64(sh + 0x18);
        const u64 ssz = dsmod_sdk::Le64(sh + 0x20);
        if (shstr_off + nm >= raw.size() || nm >= shstr_sz)
            continue;
        const char* sname = reinterpret_cast<const char*>(raw.data() + shstr_off + nm);
        if (std::strcmp(sname, ".rodata") == 0)
            ro_off = off;
        else if (std::strcmp(sname, ".rodata.str1.1") == 0) {
            str1_off = off;
            str1_sz = ssz;
        } else if (std::strcmp(sname, ".data") == 0)
            data_sz = ssz;
        else if (tp == 4 && std::strcmp(sname, ".rela.data") == 0) {
            rela_off = off;
            rela_sz = ssz;
        }
    }

    if (!ro_off || !str1_off || !rela_off || ro_off + 4 > raw.size() || rela_off + rela_sz > raw.size())
        return;

    const u32 num = dsmod_sdk::Le32(raw.data() + ro_off);
    constexpr u64 Stride = 0x40;
    if (num == 0 || static_cast<u64>(num) * Stride > data_sz)
        return;

    std::vector<const char*> ids(num, nullptr);
    std::vector<const char*> maps(num, nullptr);

    for (u64 e = 0; e + 24 <= rela_sz; e += 24) {
        const u64 r_off = dsmod_sdk::Le64(raw.data() + rela_off + e);
        const u64 r_add = dsmod_sdk::Le64(raw.data() + rela_off + e + 16);
        const u64 idx = r_off / Stride;
        const u64 fld = r_off % Stride;
        if (idx >= num || r_add >= str1_sz || str1_off + r_add >= raw.size())
            continue;
        const char* sv = reinterpret_cast<const char*>(raw.data() + str1_off + r_add);
        if (fld == 0x00)
            ids[idx] = sv;
        else if (fld == 0x28)
            maps[idx] = sv;
    }

    st.knp_to_zone.reserve(num);
    for (u32 i = 0; i < num; ++i) {
        if (!ids[i] || !maps[i])
            continue;
        const int z = MapStringToZone(maps[i]);
        if (z >= 0) {
            auto [it, inserted] = st.knp_to_zone.emplace(ids[i], z);
            if (inserted)
                st.romfs_toads_denom[z] += 1;
        }
    }

    st.romfs_loaded = !st.knp_to_zone.empty();
    if (st.romfs_loaded && host.log) {
        host.log(host.userdata, EDEN_DSMOD_LOG_INFO,
                 "DSMod: OrigamiKing loaded data_search_knp.elf.zst");
    }
}

bool ReadLibcxxString(const EdenDsmodHostApi& host, const u8* sso_bytes, std::string& out) {
    const u8 b0 = sso_bytes[0];
    if ((b0 & 1u) == 0) {
        const size_t len = b0 >> 1;
        if (len > 22)
            return false;
        out.assign(reinterpret_cast<const char*>(sso_bytes + 1), len);
        return true;
    }
    const u64 size = dsmod_sdk::Le64(sso_bytes + 8);
    const u64 ptr = dsmod_sdk::Le64(sso_bytes + 16);
    if (size == 0 || size > 128 || ptr == 0)
        return false;
    out.resize(static_cast<size_t>(size));
    return dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, ptr, out.data(), out.size());
}

void ScanSwitchTables(ModuleState& st, const EdenDsmodHostApi& host, u64 gs_p1, u64 gs_sz,
                      u64 gf_p1, u64 gf_sz) {
    int z_found[kZoneCount][CatCount]{};
    bool z_achieve[kZoneCount][CatCount]{};
    bool z_vis[kZoneCount]{};
    bool w0_play = false;
    bool olivia = false;
    bool map_ok = false;
    int total_holes = 0;
    int total_blocks = 0;
    int total_collect = 0;

    std::string key;
    key.reserve(128);

    // 1. Walk GS unordered_map<std::string, s32>
    u64 cur = gs_p1;
    const u64 gs_limit = std::min<u64>(gs_sz, 4096);
    for (u64 i = 0; i < gs_limit && cur != 0; ++i) {
        u8 node[0x30]{};
        if (!dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, cur, node, sizeof(node)))
            break;
        cur = dsmod_sdk::Le64(node + 0x00);
        const s32 val = static_cast<s32>(dsmod_sdk::Le32(node + 0x28));
        if (!ReadLibcxxString(host, node + 0x10, key))
            continue;

        constexpr std::string_view KnPrefix = "GS_SearchKNP_Phase_";
        if (key.size() > KnPrefix.size() && key.compare(0, KnPrefix.size(), KnPrefix) == 0) {
            if (val >= 3) {
                std::string_view id(key.data() + KnPrefix.size(), key.size() - KnPrefix.size());
                auto it = st.knp_to_zone.find(std::string(id));
                if (it == st.knp_to_zone.end()) {
                    const size_t us = id.rfind('_');
                    if (us != std::string_view::npos) {
                        it = st.knp_to_zone.find(std::string(id.substr(0, us)));
                    }
                }
                if (it != st.knp_to_zone.end()) {
                    z_found[it->second][CatToads] += 1;
                }
            }
            continue;
        }

        constexpr std::string_view SwPrefix = "Switch_";
        constexpr std::string_view IcSuffix = "_ItemCount";
        if (val > 0 && key.size() > SwPrefix.size() + IcSuffix.size() &&
            key.compare(0, SwPrefix.size(), SwPrefix) == 0 &&
            key.compare(key.size() - IcSuffix.size(), IcSuffix.size(), IcSuffix) == 0) {
            const int z = MapStringToZone(key);
            if (z < 0)
                continue;
            const std::string_view body(key.data() + SwPrefix.size(),
                                        key.size() - SwPrefix.size() - IcSuffix.size());
            if ((ContainsAsciiI(body, "hatena") || ContainsAsciiI(body, "block") ||
                 ContainsAsciiI(body, "renga")) &&
                !ContainsAsciiI(body, "saveblock") && !ContainsAsciiI(body, "woodbox") &&
                !ContainsAsciiI(body, "treasurebox")) {
                z_found[z][CatBlocks] += 1;
                if (std::strcmp(kZones[z].key, "w6c2") != 0)
                    total_blocks += 1;
            } else if (ContainsAsciiI(body, "treasurebox") || ContainsAsciiI(body, "tresurebox") ||
                       ContainsAsciiI(body, "treasuurebox") || ContainsAsciiI(body, "_tre_") ||
                       ContainsAsciiI(body, "tbox")) {
                z_found[z][CatTreasures] += 1;
            }
        }
    }

    // 2. Walk GF unordered_map<std::string, bool>
    cur = gf_p1;
    const u64 gf_limit = std::min<u64>(gf_sz, 16384);
    for (u64 i = 0; i < gf_limit && cur != 0; ++i) {
        u8 node[0x30]{};
        if (!dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, cur, node, sizeof(node)))
            break;
        cur = dsmod_sdk::Le64(node + 0x00);
        const u8 val = node[0x28];
        if (val == 0)
            continue;
        if (!ReadLibcxxString(host, node + 0x10, key))
            continue;

        constexpr std::string_view EnterPrefix = "GF_SYS_Enter_";
        if (key.size() > EnterPrefix.size() && key.compare(0, EnterPrefix.size(), EnterPrefix) == 0) {
            const std::string_view code(key.data() + EnterPrefix.size(),
                                        key.size() - EnterPrefix.size());
            if (code == "W0C1")
                w0_play = true;
            if (code == "W1G1")
                map_ok = true;
            if (code == "W1C1")
                olivia = true;
            const int z = FindZoneByCode(code);
            if (z >= 0)
                z_vis[z] = true;
            continue;
        }

        if (key == "GF_W0C1_FoldRoom_WelcomeTalk" || key == "GF_W0C1_MainHall_FirstEntry") {
            w0_play = true;
            continue;
        }
        if (key == "GF_W0C1_HelpOlivia_HelpOlivia") {
            olivia = true;
            w0_play = true;
            continue;
        }

        constexpr std::string_view PrepoW3G2 = "GF_SYS_PREPO_SEND_W3G2_";
        if (key.size() > PrepoW3G2.size() && key.compare(0, PrepoW3G2.size(), PrepoW3G2) == 0) {
            const int z = MapStringToZone(key);
            if (z >= 0)
                z_vis[z] = true;
            continue;
        }

        constexpr std::string_view HolePrefix = "GF_HOLE_";
        if (key.size() > HolePrefix.size() && key.compare(0, HolePrefix.size(), HolePrefix) == 0) {
            const int z = MapStringToZone(key);
            if (z >= 0) {
                z_found[z][CatHoles] += 1;
                total_holes += 1;
            }
            continue;
        }

        constexpr std::string_view CollectPrefix = "SysItem_COLLECT_";
        if (key.size() > CollectPrefix.size() &&
            key.compare(0, CollectPrefix.size(), CollectPrefix) == 0) {
            total_collect += 1;
            continue;
        }

        constexpr std::string_view AchPrefix = "GF_Achieve_";
        if (key.size() > AchPrefix.size() + 6 && key.compare(0, AchPrefix.size(), AchPrefix) == 0) {
            const int z = MapStringToZone(key);
            if (z >= 0) {
                int cat = -1;
                if (key.ends_with("_Kinopio"))
                    cat = CatToads;
                else if (key.ends_with("_Hole"))
                    cat = CatHoles;
                else if (key.ends_with("_Block"))
                    cat = CatBlocks;
                else if (key.ends_with("_Collectable"))
                    cat = CatTreasures;
                if (cat >= 0) {
                    z_achieve[z][cat] = true;
                    if (std::strcmp(kZones[z].key, "w3g2") == 0) {
                        for (const char* sub : {"W3_WEST", "W3_EAST", "W3_FWEST", "W3_FEAST"}) {
                            const int sz = FindZoneByCode(sub);
                            if (sz >= 0)
                                z_achieve[sz][cat] = true;
                        }
                    }
                }
            }
        }
    }

    // 3. Compute per-zone & per-region rollups
    int reg_found[7][CatCount]{};
    int reg_denom[7][CatCount]{};
    int reg_vis[7]{};

    for (int z = 0; z < kZoneCount; ++z) {
        const int r = kZones[z].region;
        const bool is_w6c2 = (std::strcmp(kZones[z].key, "w6c2") == 0);
        bool any_found = false;
        for (int c = 0; c < CatCount; ++c) {
            if (z_found[z][c] > 0 || z_achieve[z][c])
                any_found = true;
        }
        const bool visited = z_vis[z] || any_found;
        st.zone_visited[z] = visited ? 1 : 0;
        if (visited && r >= 1 && r <= 6)
            reg_vis[r] = 1;

        const bool include_in_region = st.opt_show_unvisited || visited;

        for (int c = 0; c < CatCount; ++c) {
            if (is_w6c2) {
                st.zone_has[z][c] = 0;
                st.zone_pct[z][c] = 0;
                st.zone_found[z][c] = 0;
                st.zone_total[z][c] = 0;
                continue;
            }
            int denom = kZones[z].denom[c];
            if (c == CatToads && st.romfs_toads_denom[z] > 0 && denom == 0) {
                denom = st.romfs_toads_denom[z];
            }
            const int found = z_found[z][c];
            if (z_achieve[z][c]) {
                const int eff_denom = std::max(denom, found);
                st.zone_has[z][c] = 1;
                st.zone_pct[z][c] = 100;
                st.zone_found[z][c] = eff_denom;
                st.zone_total[z][c] = eff_denom;
                if (include_in_region) {
                    reg_found[r][c] += eff_denom;
                    reg_denom[r][c] += eff_denom;
                }
            } else if (denom > 0) {
                const int eff_denom = std::max(denom, found);
                st.zone_has[z][c] = 1;
                st.zone_pct[z][c] = std::clamp((found * 100) / eff_denom, 0, 100);
                st.zone_found[z][c] = found;
                st.zone_total[z][c] = eff_denom;
                if (include_in_region) {
                    reg_found[r][c] += found;
                    reg_denom[r][c] += eff_denom;
                }
            } else if (found > 0) {
                st.zone_has[z][c] = 1;
                st.zone_pct[z][c] = 100;
                st.zone_found[z][c] = found;
                st.zone_total[z][c] = found;
                if (include_in_region) {
                    reg_found[r][c] += found;
                    reg_denom[r][c] += found;
                }
            } else {
                st.zone_has[z][c] = 0;
                st.zone_pct[z][c] = 0;
                st.zone_found[z][c] = 0;
                st.zone_total[z][c] = 0;
            }
        }
    }

    int reg_blocks_found = 0;
    for (int r = 1; r <= 6; ++r) {
        st.region_visited[r] = reg_vis[r];
        reg_blocks_found += reg_found[r][CatBlocks];
        for (int c = 0; c < CatCount; ++c) {
            st.region_found[r][c] = reg_found[r][c];
            st.region_total[r][c] = reg_denom[r][c];
            if (reg_denom[r][c] > 0) {
                st.region_has[r][c] = 1;
                st.region_pct[r][c] = std::clamp((reg_found[r][c] * 100) / reg_denom[r][c], 0, 100);
            } else {
                st.region_has[r][c] = 0;
                st.region_pct[r][c] = 0;
            }
        }
    }

    st.w0_playable = w0_play;
    st.olivia_joined = olivia;
    st.map_unlocked = map_ok;
    st.global_found[CatToads] = std::clamp(st.toads_total, 0, GlobalToadsMax);
    st.global_found[CatHoles] = std::clamp(total_holes, 0, GlobalHolesMax);
    st.global_found[CatBlocks] = std::clamp(std::max(total_blocks, reg_blocks_found), 0, GlobalBlocksMax);
    st.global_found[CatTreasures] = std::clamp(total_collect, 0, GlobalTreasuresMax);
    st.has_scan = true;
}

void PublishEquipGroup(const EdenDsmodHostApi& host, const char* prefix,
                       const ModuleState::EquipSlot* slots, int count) {
    char key_buf[64]{};
    char uri_buf[160]{};
    for (int i = 0; i < count; ++i) {
        const auto& s = slots[i];
        const bool has_name = s.active && !s.name.empty();
        const bool has_icon = s.active && !s.icon.empty();
        std::snprintf(key_buf, sizeof(key_buf), "mod.equip.%s%d.has_name", prefix, i);
        host.publish_i64(host.userdata, key_buf, has_name ? 1 : 0);
        std::snprintf(key_buf, sizeof(key_buf), "mod.equip.%s%d.has_icon", prefix, i);
        host.publish_i64(host.userdata, key_buf, has_icon ? 1 : 0);
        std::snprintf(key_buf, sizeof(key_buf), "mod.equip.%s%d.is_inf", prefix, i);
        host.publish_i64(host.userdata, key_buf, (s.active && s.is_inf) ? 1 : 0);
        std::snprintf(key_buf, sizeof(key_buf), "mod.equip.%s%d.at_risk", prefix, i);
        host.publish_i64(host.userdata, key_buf, (s.active && s.at_risk) ? 1 : 0);
        if (host.publish_text) {
            std::snprintf(key_buf, sizeof(key_buf), "mod.equip.%s%d.name", prefix, i);
            host.publish_text(host.userdata, key_buf, has_name ? s.name.c_str() : "");
            std::snprintf(key_buf, sizeof(key_buf), "mod.equip.%s%d.stats", prefix, i);
            host.publish_text(host.userdata, key_buf, s.active ? s.stats.c_str() : "");
            std::snprintf(key_buf, sizeof(key_buf), "mod.equip.%s%d.hits", prefix, i);
            host.publish_text(host.userdata, key_buf, s.active ? s.hits.c_str() : "");
            std::snprintf(key_buf, sizeof(key_buf), "mod.equip.%s%d.icon", prefix, i);
            if (has_icon) {
                std::snprintf(uri_buf, sizeof(uri_buf), "module:tok:item/%s", s.icon.c_str());
                host.publish_text(host.userdata, key_buf, uri_buf);
            } else {
                host.publish_text(host.userdata, key_buf, "");
            }
        }
    }
}

int WorldCodeToRegion(std::string_view world) {
    if (world == "W1" || world == "W7") return 1;
    if (world == "W2") return 2;
    if (world == "W3") return 3;
    if (world == "W4") return 4;
    if (world == "W5") return 5;
    if (world == "W6") return 6;
    return 0;
}

struct ZoneMapMeta {
    const char* name;
    double x;
    double y;
};

ZoneMapMeta LookupZoneMeta(int z) {
    if (z < 0 || z >= kZoneCount)
        return {"", 0.50, 0.50};
    const std::string_view code = kZones[z].code;
    // W1 Red Streamer
    if (code == "W1C1") return {"Whispering Woods", 0.21, 0.22};
    if (code == "W1G1") return {"Toad Town", 0.25, 0.62};
    if (code == "W1C2") return {"Graffiti Underground", 0.15, 0.48};
    if (code == "W1G2") return {"Picnic Road", 0.48, 0.56};
    if (code == "W1G3") return {"Overlook Mountain", 0.74, 0.45};
    if (code == "W1C3") return {"Earth Vellumental Temple", 0.72, 0.72};
    if (code == "W1C4") return {"Overlook Tower", 0.76, 0.19};
    // W2 Blue Streamer
    if (code == "W2G1") return {"Autumn Mountain", 0.21, 0.46};
    if (code == "W2C1") return {"Chestnut Valley", 0.23, 0.68};
    if (code == "W2C2") return {"Water Shrine", 0.45, 0.28};
    if (code == "W2C3") return {"Eddy River", 0.51, 0.44};
    if (code == "W2G2") return {"Shogun Studios", 0.66, 0.54};
    if (code == "W2C4") return {"Ninja Attraction", 0.79, 0.37};
    if (code == "W2C5") return {"Big Sho' Theater", 0.79, 0.59};
    // W3 Yellow Streamer
    if (code == "W3G1") return {"Sweetpaper Valley", 0.17, 0.16};
    if (code == "W3C1") return {"Breezy Tunnel", 0.23, 0.34};
    if (code == "W3G3") return {"Shroom City", 0.35, 0.36};
    if (code == "W3G2") return {"Scorching Sandpaper Desert", 0.52, 0.52};
    if (code == "W3C2") return {"Scorching Sandpaper Minor", 0.51, 0.49};
    if (code == "W3_WEST") return {"Sandpaper West", 0.23, 0.50};
    if (code == "W3_EAST") return {"Sandpaper East", 0.77, 0.34};
    if (code == "W3_FWEST") return {"Sandpaper Far West", 0.24, 0.70};
    if (code == "W3_FEAST") return {"Sandpaper Far East", 0.74, 0.58};
    if (code == "W3C3") return {"Fire Vellumental Cave", 0.50, 0.62};
    if (code == "W3C4") return {"Temple of Shrooms", 0.76, 0.38};
    // W4 Purple Streamer
    if (code == "W4G1") return {"The Great Sea", 0.47, 0.64};
    if (code == "W4C1") return {"The Princess Peach", 0.43, 0.78};
    if (code == "W4_DIAM") return {"Diamond Island", 0.57, 0.37};
    if (code == "W4C2") return {"Ice Vellumental Mountain", 0.57, 0.28};
    if (code == "W4C3") return {"Sea Tower", 0.25, 0.21};
    if (code == "W4_SPADE") return {"Spade Island", 0.58, 0.11};
    if (code == "W4_CLUB") return {"Club Island", 0.37, 0.33};
    if (code == "W4_MOON") return {"Full Moon Island", 0.77, 0.32};
    if (code == "W4_MUSH") return {"Mushroom Island", 0.77, 0.53};
    if (code == "W4_BONE") return {"Bonehead Island", 0.90, 0.72};
    if (code == "W4_HEART") return {"Heart Island", 0.58, 0.58};
    // W5 Green Streamer
    if (code == "W5G1") return {"Shangri-Spa", 0.52, 0.54};
    if (code == "W5C2") return {"Spring of Jungle Mist", 0.47, 0.33};
    if (code == "W5C1") return {"Spring of Rainbows", 0.76, 0.59};
    if (code == "W5C3") return {"Bowser's Castle", 0.59, 0.23};
    // W6 Final Area
    if (code == "W6C1") return {"Hotfoot Crater", 0.50, 0.71};
    if (code == "W6C2") return {"Origami Castle", 0.50, 0.30};
    return {"", 0.50, 0.50};
}

std::pair<double, double> LookupRegionMarkerPos(std::string_view active_map, int cur_region) {
    const int z = MapStringToZone(active_map);
    if (z >= 0) {
        const auto m = LookupZoneMeta(z);
        return {m.x, m.y};
    }
    switch (cur_region) {
    case 1: return {0.25, 0.62};
    case 2: return {0.51, 0.44};
    case 3: return {0.52, 0.52};
    case 4: return {0.47, 0.64};
    case 5: return {0.52, 0.54};
    case 6: return {0.50, 0.30};
    default: return {0.50, 0.50};
    }
}

int CollectRegionZones(int region, int* out_zones, int max_out) {
    int count = 0;
    for (int z = 0; z < kZoneCount && count < max_out; ++z) {
        if (kZones[z].region == region)
            out_zones[count++] = z;
    }
    return count;
}

void PublishOutputs(const ModuleState& st, const EdenDsmodHostApi& host) {
    static constexpr const char* kCatNames[CatCount] = {"toads", "holes", "blocks", "treasures"};

    const int cur_region = WorldCodeToRegion(st.active_world);
    const int cur_zone = MapStringToZone(st.active_map);
    const int active_region = (st.map_selected_region >= 1 && st.map_selected_region <= 6)
                                  ? st.map_selected_region
                                  : ((cur_region >= 1 && cur_region <= 6) ? cur_region : 1);
    const bool map_unlocked = st.map_unlocked && st.active_world != "W0";
    const bool map_pinned = (st.map_selected_region >= 1 && st.map_selected_region <= 6 &&
                             st.map_selected_region != cur_region);
    const bool marker_visible =
        map_unlocked && cur_region >= 1 && cur_region <= 6 && active_region == cur_region;
    auto [marker_x, marker_y] = LookupRegionMarkerPos(st.active_map, cur_region);
    if (cur_zone >= 0 && cur_zone < kZoneCount && st.bfres_zone_pos[cur_zone].valid) {
        marker_x = st.bfres_zone_pos[cur_zone].x;
        marker_y = st.bfres_zone_pos[cur_zone].y;
    }

    static constexpr const char* kMapBgUris[7] = {
        "",
        "module:tok:map/composite/w1",
        "module:tok:map/composite/w2",
        "module:tok:map/composite/w3",
        "module:tok:map/composite/w4",
        "module:tok:map/composite/w5",
        "module:tok:map/composite/w6",
    };

    host.publish_i64(host.userdata, "mod.ready", 1);
    host.publish_i64(host.userdata, "mod.playable", st.is_playable ? 1 : 0);
    host.publish_i64(host.userdata, "mod.in_game", st.is_playable ? 1 : 0);
    host.publish_i64(host.userdata, "mod.in_battle", st.in_battle ? 1 : 0);
    host.publish_i64(host.userdata, "mod.btl.enemy_count", st.btl_enemy_count);
    host.publish_i64(host.userdata, "mod.btl.wave_cur", st.btl_wave_cur);
    host.publish_i64(host.userdata, "mod.btl.wave_max", st.btl_wave_max);
    host.publish_i64(host.userdata, "mod.btl.lineup_active", (st.in_battle && st.btl_lineup_active) ? 1 : 0);
    host.publish_i64(host.userdata, "mod.btl.has_partner", (st.in_battle && st.btl_has_partner) ? 1 : 0);
    host.publish_i64(host.userdata, "mod.btl.partner_count", st.in_battle ? st.btl_partner_count : 0);
    host.publish_i64(host.userdata, "mod.btl.group_count", st.in_battle ? st.btl_group_count : 0);
    const int btl_scroll_w = (st.in_battle && st.btl_group_count > 2) ? (st.btl_group_count * 461 - 16) : 0;
    host.publish_i64(host.userdata, "mod.btl.scroll_w", btl_scroll_w);
    if (host.publish_text) {
        host.publish_text(host.userdata, "mod.btl.phase", st.in_battle ? st.btl_phase.c_str() : "");
        host.publish_text(host.userdata, "mod.btl.wave", st.in_battle ? st.btl_wave.c_str() : "");
        host.publish_text(host.userdata, "mod.btl.wave_text", st.in_battle ? st.btl_wave_text.c_str() : "");
        host.publish_text(host.userdata, "mod.btl.bonus", st.in_battle ? st.btl_bonus.c_str() : "");
        host.publish_text(host.userdata, "mod.btl.lineup_bonus", st.in_battle ? st.btl_lineup_bonus.c_str() : "");
        host.publish_text(host.userdata, "mod.btl.partner_name",
                          (st.in_battle && st.btl_has_partner) ? st.btl_partner_name.c_str() : "");
        for (int p = 0; p < 2; ++p) {
            char pkey[64]{};
            const bool pvis = (st.in_battle && p < st.btl_partner_count);
            std::snprintf(pkey, sizeof(pkey), "mod.btl.partner.%d.name", p);
            host.publish_text(host.userdata, pkey, pvis ? st.btl_partners[p].name.c_str() : "");
            std::snprintf(pkey, sizeof(pkey), "mod.btl.partner.%d.status", p);
            host.publish_text(host.userdata, pkey, pvis ? st.btl_partners[p].status.c_str() : "");
        }
    }
    for (int g = 0; g < 6; ++g) {
        char gkey[64]{};
        const auto& grp = st.btl_groups[g];
        const bool gvis = (st.in_battle && grp.visible);
        std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.visible", g);
        host.publish_i64(host.userdata, gkey, gvis ? 1 : 0);
        std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.count", g);
        host.publish_i64(host.userdata, gkey, gvis ? grp.count : 0);
        std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.atk", g);
        host.publish_i64(host.userdata, gkey, gvis ? grp.atk : 0);
        std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.trait_kind", g);
        host.publish_i64(host.userdata, gkey, gvis ? grp.trait_kind : 0);
        std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.unit_count", g);
        host.publish_i64(host.userdata, gkey, gvis ? grp.unit_count : 0);
        if (host.publish_text) {
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.name", g);
            host.publish_text(host.userdata, gkey, gvis ? grp.name.c_str() : "");
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.icon", g);
            host.publish_text(host.userdata, gkey, gvis ? grp.icon.c_str() : "");
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.monogram", g);
            host.publish_text(host.userdata, gkey, gvis ? grp.monogram.c_str() : "");
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.count_text", g);
            host.publish_text(host.userdata, gkey, gvis ? grp.count_text.c_str() : "");
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.atk_text", g);
            host.publish_text(host.userdata, gkey, gvis ? grp.atk_text.c_str() : "");
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.trait_tag", g);
            host.publish_text(host.userdata, gkey, gvis ? grp.trait_tag.c_str() : "");
        }
        for (int u = 0; u < 12; ++u) {
            const auto& us = grp.units[u];
            const bool uvis = (gvis && us.visible);
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.unit.%d.visible", g, u);
            host.publish_i64(host.userdata, gkey, uvis ? 1 : 0);
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.unit.%d.targeted", g, u);
            host.publish_i64(host.userdata, gkey, (uvis && us.targeted) ? 1 : 0);
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.unit.%d.cur_hp", g, u);
            host.publish_i64(host.userdata, gkey, uvis ? us.cur_hp : 0);
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.unit.%d.max_hp", g, u);
            host.publish_i64(host.userdata, gkey, uvis ? std::max(1, us.max_hp) : 1);
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.unit.%d.hp_pct", g, u);
            host.publish_i64(host.userdata, gkey, uvis ? us.hp_pct : 0);
            std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.unit.%d.hp_tier", g, u);
            host.publish_i64(host.userdata, gkey, uvis ? us.hp_tier : 0);
            if (host.publish_text) {
                std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.unit.%d.index_label", g, u);
                host.publish_text(host.userdata, gkey, uvis ? us.index_label.c_str() : "");
                std::snprintf(gkey, sizeof(gkey), "mod.btl.group.%d.unit.%d.hp_text", g, u);
                host.publish_text(host.userdata, gkey, uvis ? us.hp_text.c_str() : "");
            }
        }
    }
    for (int i = 0; i < 4; ++i) {
        char bkey[64]{};
        const auto& eg = st.btl_enemies[i];
        std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.visible", i);
        host.publish_i64(host.userdata, bkey, eg.visible ? 1 : 0);
        std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.count", i);
        host.publish_i64(host.userdata, bkey, eg.count);
        std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.hp", i);
        host.publish_i64(host.userdata, bkey, eg.hp);
        std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.hp_max", i);
        host.publish_i64(host.userdata, bkey, std::max(1, eg.hp_max));
        std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.unit_hp", i);
        host.publish_i64(host.userdata, bkey, eg.unit_hp);
        std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.unit_hp_max", i);
        host.publish_i64(host.userdata, bkey, std::max(1, eg.unit_hp_max));
        std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.badge", i);
        host.publish_i64(host.userdata, bkey, eg.badge_kind);
        if (host.publish_text) {
            std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.name", i);
            host.publish_text(host.userdata, bkey, eg.visible ? eg.name.c_str() : "");
            std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.count_text", i);
            host.publish_text(host.userdata, bkey, eg.visible ? eg.count_text.c_str() : "");
            std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.hp_each_text", i);
            host.publish_text(host.userdata, bkey, eg.visible ? eg.hp_each_text.c_str() : "");
            std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.hp_total_text", i);
            host.publish_text(host.userdata, bkey, eg.visible ? eg.hp_total_text.c_str() : "");
            std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.hint", i);
            host.publish_text(host.userdata, bkey, eg.visible ? eg.hint.c_str() : "");
            std::snprintf(bkey, sizeof(bkey), "mod.btl.enemy.%d.counter", i);
            host.publish_text(host.userdata, bkey, eg.visible ? eg.counter.c_str() : "");
        }
    }
    if (host.publish_f64) {
        double sep_x = 0.200;
        if (st.active_world == "W0") sep_x = 0.206;
        else if (st.active_world == "W6") sep_x = 0.224;
        else if (st.active_world == "W1" || st.active_world == "W7") sep_x = 0.278;
        else if (st.active_world == "W2") sep_x = 0.294;
        else if (st.active_world == "W5") sep_x = 0.310;
        else if (st.active_world == "W3" || st.active_world == "W4") sep_x = 0.328;
        host.publish_f64(host.userdata, "mod.hdr.sep_x", sep_x);
    }
    for (int c = 0; c < CatCount; ++c) {
        const int cz_found = (cur_zone >= 0 && cur_zone < kZoneCount && st.has_scan)
                                 ? st.zone_found[cur_zone][c]
                                 : 0;
        const int cz_total = (cur_zone >= 0 && cur_zone < kZoneCount && st.has_scan)
                                 ? st.zone_total[cur_zone][c]
                                 : 0;
        char ckey[48]{};
        std::snprintf(ckey, sizeof(ckey), "mod.cur_zone.%s", kCatNames[c]);
        host.publish_i64(host.userdata, ckey, cz_found);
        std::snprintf(ckey, sizeof(ckey), "mod.cur_zone.%s_max", kCatNames[c]);
        host.publish_i64(host.userdata, ckey, cz_total);
    }
    host.publish_i64(host.userdata, "mod.map.unlocked", map_unlocked ? 1 : 0);
    host.publish_i64(host.userdata, "mod.map.cur_region", cur_region);
    host.publish_i64(host.userdata, "mod.map.active_region", active_region);
    host.publish_i64(host.userdata, "mod.map.is_pinned", map_pinned ? 1 : 0);

    // Region zone pins (0..10) + selected zone callout (resolved before zoom viewport)
    int reg_zones[11]{};
    const int reg_zone_count = CollectRegionZones(active_region, reg_zones, 11);
    int sel_zone = -1;
    if (st.map_selected_zone >= 0 && st.map_selected_zone < kZoneCount &&
        kZones[st.map_selected_zone].region == active_region &&
        (st.opt_show_unvisited || !st.has_scan || st.zone_visited[st.map_selected_zone] != 0)) {
        sel_zone = st.map_selected_zone;
    } else if (active_region == cur_region && cur_zone >= 0 && cur_zone < kZoneCount) {
        sel_zone = cur_zone;
    } else {
        for (int p = 0; p < reg_zone_count; ++p) {
            const int z = reg_zones[p];
            if (st.opt_show_unvisited || !st.has_scan || st.zone_visited[z] != 0) {
                sel_zone = z;
                break;
            }
        }
    }

    static constexpr double kZoomLevels[3] = {1.0, 1.5, 2.0};
    const int zidx = std::clamp(st.map_zoom_idx, 0, 2);
    const double zoom = st.map_follow ? ((zidx == 0) ? 1.75 : kZoomLevels[zidx]) : kZoomLevels[zidx];
    double focus_x = 0.5, focus_y = 0.5;
    if (st.map_follow && marker_visible) {
        focus_x = marker_x;
        focus_y = marker_y;
    } else if (sel_zone >= 0 && sel_zone < kZoneCount) {
        const auto meta = LookupZoneMeta(sel_zone);
        focus_x = st.bfres_zone_pos[sel_zone].valid ? st.bfres_zone_pos[sel_zone].x : meta.x;
        focus_y = st.bfres_zone_pos[sel_zone].valid ? st.bfres_zone_pos[sel_zone].y : meta.y;
    } else if (marker_visible) {
        focus_x = marker_x;
        focus_y = marker_y;
    }
    double vx0 = 0.0, vy0 = 0.0;
    if (zoom > 1.01) {
        const double half_w = 0.5 / zoom;
        const double half_h = 0.5 / zoom;
        const double cx = std::clamp(focus_x, half_w, 1.0 - half_w);
        const double cy = std::clamp(focus_y, half_h, 1.0 - half_h);
        vx0 = cx - half_w;
        vy0 = cy - half_h;
    }
    auto to_view = [&](double nx, double ny, double& ox, double& oy) -> bool {
        ox = (nx - vx0) * zoom;
        oy = (ny - vy0) * zoom;
        return ox >= -0.02 && ox <= 1.02 && oy >= -0.02 && oy <= 1.02;
    };

    double view_marker_x = 0.5, view_marker_y = 0.5;
    const bool view_marker_vis = marker_visible && to_view(marker_x, marker_y, view_marker_x, view_marker_y);
    host.publish_i64(host.userdata, "mod.map.follow", st.map_follow ? 1 : 0);
    if (host.publish_f64)
        host.publish_f64(host.userdata, "mod.map.zoom", zoom);
    host.publish_i64(host.userdata, "mod.map.marker_visible", view_marker_vis ? 1 : 0);
    if (host.publish_f64) {
        host.publish_f64(host.userdata, "mod.map.marker_x", std::clamp(view_marker_x, 0.0, 1.0));
        host.publish_f64(host.userdata, "mod.map.marker_y", std::clamp(view_marker_y, 0.0, 1.0));
    }
    if (host.publish_text) {
        if (active_region >= 1 && active_region <= 6) {
            if (zoom <= 1.01) {
                host.publish_text(host.userdata, "mod.map.bg_icon", kMapBgUris[active_region]);
            } else {
                char bg_uri[96]{};
                const int zp = static_cast<int>(zoom * 100.0 + 0.5);
                const int xm = static_cast<int>(vx0 * 1000.0 + 0.5);
                const int ym = static_cast<int>(vy0 * 1000.0 + 0.5);
                std::snprintf(bg_uri, sizeof(bg_uri), "%s/z%d_%d_%d", kMapBgUris[active_region], zp, xm, ym);
                host.publish_text(host.userdata, "mod.map.bg_icon", bg_uri);
            }
        } else {
            host.publish_text(host.userdata, "mod.map.bg_icon", "");
        }
    }

    for (int p = 0; p < 11; ++p) {
        char key[64]{};
        bool exists = false;
        bool vis = false;
        bool in_view = false;
        double px = 0.5, py = 0.5;
        double vpx = 0.5, vpy = 0.5;
        if (map_unlocked && p < reg_zone_count) {
            exists = true;
            const int z = reg_zones[p];
            const std::string_view zcode = kZones[z].code;
            bool visited = !st.has_scan || st.zone_visited[z] != 0 || z == cur_zone;
            if (!visited && zcode == "W3C2") {
                const int g2 = FindZoneByCode("W3G2");
                if (g2 >= 0 && st.zone_visited[g2] != 0)
                    visited = true;
            } else if (!visited && (zcode == "W4_DIAM" || zcode == "W4_SPADE" || zcode == "W4_CLUB" ||
                                    zcode == "W4_MOON" || zcode == "W4_MUSH" || zcode == "W4_BONE" ||
                                    zcode == "W4_HEART")) {
                const int g1 = FindZoneByCode("W4G1");
                if (g1 >= 0 && st.zone_visited[g1] != 0)
                    visited = true;
            }
            const auto meta = LookupZoneMeta(z);
            px = st.bfres_zone_pos[z].valid ? st.bfres_zone_pos[z].x : meta.x;
            py = st.bfres_zone_pos[z].valid ? st.bfres_zone_pos[z].y : meta.y;
            in_view = to_view(px, py, vpx, vpy);
            vis = in_view && (st.opt_show_unvisited || visited);
        }
        std::snprintf(key, sizeof(key), "mod.map.pin.%d.visible", p);
        host.publish_i64(host.userdata, key, vis ? 1 : 0);
        std::snprintf(key, sizeof(key), "mod.map.pin.%d.visited", p);
        host.publish_i64(host.userdata, key, vis ? 1 : 0);
        std::snprintf(key, sizeof(key), "mod.map.pin.%d.muted", p);
        host.publish_i64(host.userdata, key, (exists && in_view && !vis) ? 1 : 0);
        const bool is_sel = vis && (p < reg_zone_count) && (reg_zones[p] == sel_zone);
        std::snprintf(key, sizeof(key), "mod.map.pin.%d.selected", p);
        host.publish_i64(host.userdata, key, is_sel ? 1 : 0);
        std::snprintf(key, sizeof(key), "mod.map.pin.%d.unselected", p);
        host.publish_i64(host.userdata, key, (vis && !is_sel) ? 1 : 0);
        if (host.publish_text) {
            std::snprintf(key, sizeof(key), "mod.map.pin.%d.name", p);
            host.publish_text(host.userdata, key,
                              (vis && p < reg_zone_count) ? LookupZoneMeta(reg_zones[p]).name : "");
        }
        if (host.publish_f64) {
            double lx = px;
            double ly = py;
            if (vis && p < reg_zone_count) {
                const std::string_view zcode = kZones[reg_zones[p]].code;
                if (zcode == "W2G2") {
                    lx = std::clamp(px - 0.045, 0.08, 0.92);
                    ly = std::clamp(py + 0.095, 0.08, 0.92);
                } else if (zcode == "W3G3") {
                    ly = std::clamp(py - 0.068, 0.04, 0.92);
                } else if (zcode == "W3_FWEST") {
                    lx = std::clamp(px - 0.045, 0.14, 0.88);
                } else if (zcode == "W3_FEAST") {
                    lx = std::clamp(px + 0.045, 0.12, 0.86);
                } else if (zcode == "W3C4" || zcode == "W3G2" || zcode == "W3C1" || zcode == "W3G1") {
                    lx = std::clamp(px - 0.165, 0.14, 0.88);
                    ly = std::clamp(py + 0.055, 0.08, 0.92);
                } else if (zcode == "W3C2") {
                    lx = std::clamp(px - 0.065, 0.14, 0.88);
                    ly = std::clamp(py + 0.088, 0.08, 0.92);
                } else if (zcode == "W3C3") {
                    lx = std::clamp(px + 0.055, 0.12, 0.84);
                    ly = std::clamp(py + 0.095, 0.08, 0.92);
                } else if (zcode == "W6C1" || zcode == "W6C2") {
                    lx = std::clamp(px + 0.145, 0.12, 0.86);
                    ly = std::clamp(py + 0.055, 0.08, 0.92);
                }
            }
            double vlx = 0.5, vly = 0.5;
            to_view(lx, ly, vlx, vly);
            std::snprintf(key, sizeof(key), "mod.map.pin.%d.x", p);
            host.publish_f64(host.userdata, key, std::clamp(vpx, 0.0, 1.0));
            std::snprintf(key, sizeof(key), "mod.map.pin.%d.y", p);
            host.publish_f64(host.userdata, key, std::clamp(vpy, 0.0, 1.0));
            std::snprintf(key, sizeof(key), "mod.map.pin.%d.lbl_x", p);
            host.publish_f64(host.userdata, key, std::clamp(vlx, 0.06, 0.94));
            std::snprintf(key, sizeof(key), "mod.map.pin.%d.lbl_y", p);
            host.publish_f64(host.userdata, key, std::clamp(vly, 0.06, 0.96));
        }
    }

    const bool sel_vis = map_unlocked && sel_zone >= 0 && sel_zone < kZoneCount;
    host.publish_i64(host.userdata, "mod.map.sel.visible", sel_vis ? 1 : 0);
    if (sel_vis) {
        const auto meta = LookupZoneMeta(sel_zone);
        if (host.publish_text) {
            host.publish_text(host.userdata, "mod.map.sel.name", meta.name);
        }
        int total_sum = 0;
        for (int c = 0; c < CatCount; ++c) {
            const int found = st.has_scan ? st.zone_found[sel_zone][c] : 0;
            const int total = st.has_scan ? st.zone_total[sel_zone][c] : 0;
            total_sum += total;
            char key[64]{};
            std::snprintf(key, sizeof(key), "mod.map.sel.%s", kCatNames[c]);
            host.publish_i64(host.userdata, key, found);
            std::snprintf(key, sizeof(key), "mod.map.sel.%s_max", kCatNames[c]);
            host.publish_i64(host.userdata, key, total);
        }
        host.publish_i64(host.userdata, "mod.map.sel.has_stats", total_sum > 0 ? 1 : 0);
    } else {
        if (host.publish_text)
            host.publish_text(host.userdata, "mod.map.sel.name", "");
        host.publish_i64(host.userdata, "mod.map.sel.has_stats", 0);
    }
    host.publish_i64(host.userdata, "mod.opt.show_unvisited", st.opt_show_unvisited ? 1 : 0);
    host.publish_i64(host.userdata, "mod.opt.spoiler_safe", st.opt_spoiler_safe ? 1 : 0);
    host.publish_i64(host.userdata, "mod.opt.show_dmg", st.opt_show_dmg ? 1 : 0);
    host.publish_i64(host.userdata, "mod.opt.standby_cutscenes", st.opt_standby_cutscenes ? 1 : 0);

    // Cheats tab snapshot bindings
    const bool hp_changed = (st.session_start_hp_max > 0 && st.cur_hp_max > 0 &&
                             st.cur_hp_max != st.session_start_hp_max);
    int active_cheats = 0;
    if (st.cheat_speed != 0) ++active_cheats;
    if (st.cheat_star) ++active_cheats;
    if (st.cheat_inf_hp) ++active_cheats;
    if (st.cheat_inf_confetti) ++active_cheats;
    if (st.cheat_weak_enemies) ++active_cheats;
    if (st.cheat_actions5) ++active_cheats;
    if (st.cheat_inf_durability) ++active_cheats;
    if (hp_changed) ++active_cheats;

    host.publish_i64(host.userdata, "mod.cheat.speed", st.cheat_speed);
    host.publish_i64(host.userdata, "mod.cheat.star", st.cheat_star ? 1 : 0);
    host.publish_i64(host.userdata, "mod.cheat.inf_hp", st.cheat_inf_hp ? 1 : 0);
    host.publish_i64(host.userdata, "mod.cheat.inf_confetti", st.cheat_inf_confetti ? 1 : 0);
    host.publish_i64(host.userdata, "mod.cheat.weak_enemies", st.cheat_weak_enemies ? 1 : 0);
    host.publish_i64(host.userdata, "mod.cheat.actions5", st.cheat_actions5 ? 1 : 0);
    host.publish_i64(host.userdata, "mod.cheat.inf_durability", st.cheat_inf_durability ? 1 : 0);
    host.publish_i64(host.userdata, "mod.cheat.cur_hp_max", st.cur_hp_max);
    host.publish_i64(host.userdata, "mod.cheat.session_hp_max", st.session_start_hp_max);
    host.publish_i64(host.userdata, "mod.cheat.hp_changed", hp_changed ? 1 : 0);
    host.publish_i64(host.userdata, "mod.cheat.active_count", active_cheats);
    if (host.publish_text) {
        char buf[64]{};
        if (st.cur_hp_max > 0) {
            std::snprintf(buf, sizeof(buf), "MAX HEALTH POINTS (CURRENT %d)", st.cur_hp_max);
        } else {
            std::snprintf(buf, sizeof(buf), "MAX HEALTH POINTS (CURRENT --)");
        }
        host.publish_text(host.userdata, "mod.cheat.hp_header", buf);
        if (st.session_start_hp_max > 0) {
            std::snprintf(buf, sizeof(buf), "Restore to %d", st.session_start_hp_max);
        } else {
            std::snprintf(buf, sizeof(buf), "Restore to --");
        }
        host.publish_text(host.userdata, "mod.cheat.restore_label", buf);
        std::snprintf(buf, sizeof(buf), "Active Cheats: %d", active_cheats);
        host.publish_text(host.userdata, "mod.cheat.active_text", buf);
    }
    host.publish_i64(host.userdata, "mod.toads_total", st.toads_total);

    PublishEquipGroup(host, "hammer", st.hammers, 4);
    PublishEquipGroup(host, "boots", st.boots, 4);
    PublishEquipGroup(host, "amulet", st.amulets, 6);

    host.publish_i64(host.userdata, "mod.party.count", st.party_count);
    for (int i = 0; i < 3; ++i) {
        char pkey[48]{};
        std::snprintf(pkey, sizeof(pkey), "mod.party.%d.active", i);
        host.publish_i64(host.userdata, pkey, st.party[i].active ? 1 : 0);
        if (host.publish_text) {
            std::snprintf(pkey, sizeof(pkey), "mod.party.%d.name", i);
            host.publish_text(host.userdata, pkey, st.party[i].active ? st.party[i].name.c_str() : "");
            std::snprintf(pkey, sizeof(pkey), "mod.party.%d.icon", i);
            host.publish_text(host.userdata, pkey, st.party[i].active ? st.party[i].icon.c_str() : "");
        }
    }

    if (!st.has_scan)
        return;

    host.publish_i64(host.userdata, "mod.global.toads", st.global_found[CatToads]);
    host.publish_i64(host.userdata, "mod.global.toads_max", GlobalToadsMax);
    host.publish_i64(host.userdata, "mod.global.holes", st.global_found[CatHoles]);
    host.publish_i64(host.userdata, "mod.global.holes_max", GlobalHolesMax);
    host.publish_i64(host.userdata, "mod.global.blocks", st.global_found[CatBlocks]);
    host.publish_i64(host.userdata, "mod.global.blocks_max", GlobalBlocksMax);
    host.publish_i64(host.userdata, "mod.global.treasures", st.global_found[CatTreasures]);
    host.publish_i64(host.userdata, "mod.global.treasures_max", GlobalTreasuresMax);

    char key_buf[64]{};
    for (int r = 1; r <= 6; ++r) {
        std::snprintf(key_buf, sizeof(key_buf), "mod.r.w%d.show_tab", r);
        host.publish_i64(host.userdata, key_buf,
                         (st.opt_show_unvisited || st.region_visited[r]) ? 1 : 0);
        for (int c = 0; c < CatCount; ++c) {
            std::snprintf(key_buf, sizeof(key_buf), "mod.r.w%d.%s_pct", r, kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.region_pct[r][c]);
            std::snprintf(key_buf, sizeof(key_buf), "mod.r.w%d.%s_has", r, kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.region_has[r][c]);
            std::snprintf(key_buf, sizeof(key_buf), "mod.r.w%d.%s_found", r, kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.region_found[r][c]);
            std::snprintf(key_buf, sizeof(key_buf), "mod.r.w%d.%s_total", r, kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.region_total[r][c]);
        }
    }

    for (int z = 0; z < kZoneCount; ++z) {
        std::snprintf(key_buf, sizeof(key_buf), "mod.z.%s.visited", kZones[z].key);
        host.publish_i64(host.userdata, key_buf, st.zone_visited[z]);
        for (int c = 0; c < CatCount; ++c) {
            std::snprintf(key_buf, sizeof(key_buf), "mod.z.%s.%s_pct", kZones[z].key, kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.zone_pct[z][c]);
            std::snprintf(key_buf, sizeof(key_buf), "mod.z.%s.%s_has", kZones[z].key, kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.zone_has[z][c]);
            std::snprintf(key_buf, sizeof(key_buf), "mod.z.%s.%s_found", kZones[z].key, kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.zone_found[z][c]);
            std::snprintf(key_buf, sizeof(key_buf), "mod.z.%s.%s_total", kZones[z].key, kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.zone_total[z][c]);
        }
    }

    // Sequentially packed Progress zone slots (0..11) with zero blank gaps
    const int prog_region = (st.prog_selected_region >= 1 && st.prog_selected_region <= 6)
                                ? st.prog_selected_region
                                : ((cur_region >= 1 && cur_region <= 6) ? cur_region : 1);
    host.publish_i64(host.userdata, "mod.prog.active_region", prog_region);
    int slot_idx = 0;
    // Slot 0: All Areas for prog_region
    {
        host.publish_i64(host.userdata, "mod.prog.slot.0.visible", 1);
        host.publish_i64(host.userdata, "mod.prog.slot.0.is_all", 1);
        host.publish_i64(host.userdata, "mod.prog.slot.0.is_here", 0);
        if (host.publish_text)
            host.publish_text(host.userdata, "mod.prog.slot.0.name", "All Areas");
        for (int c = 0; c < CatCount; ++c) {
            std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.0.%s", kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.region_found[prog_region][c]);
            std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.0.%s_max", kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.region_total[prog_region][c]);
        }
        slot_idx = 1;
    }
    for (int z = 0; z < kZoneCount && slot_idx < 12; ++z) {
        if (kZones[z].region != prog_region)
            continue;
        const std::string_view zcode = kZones[z].code;
        // Skip W4 Great Sea sub-island pins from Progress list (counted under W4G1)
        if (zcode == "W4_SPADE" || zcode == "W4_CLUB" || zcode == "W4_MOON" ||
            zcode == "W4_MUSH" || zcode == "W4_BONE" || zcode == "W4_HEART") {
            continue;
        }
        const bool z_vis = st.opt_show_unvisited || st.zone_visited[z] != 0 || z == cur_zone;
        if (!z_vis)
            continue;
        std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.%d.visible", slot_idx);
        host.publish_i64(host.userdata, key_buf, 1);
        std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.%d.is_all", slot_idx);
        host.publish_i64(host.userdata, key_buf, 0);
        std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.%d.is_here", slot_idx);
        host.publish_i64(host.userdata, key_buf, (z == cur_zone) ? 1 : 0);
        if (host.publish_text) {
            std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.%d.name", slot_idx);
            host.publish_text(host.userdata, key_buf, LookupZoneMeta(z).name);
        }
        for (int c = 0; c < CatCount; ++c) {
            std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.%d.%s", slot_idx, kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.zone_found[z][c]);
            std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.%d.%s_max", slot_idx, kCatNames[c]);
            host.publish_i64(host.userdata, key_buf, st.zone_total[z][c]);
        }
        ++slot_idx;
    }
    host.publish_i64(host.userdata, "mod.prog.zone_count", slot_idx);
    for (int s = slot_idx; s < 12; ++s) {
        std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.%d.visible", s);
        host.publish_i64(host.userdata, key_buf, 0);
        std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.%d.is_all", s);
        host.publish_i64(host.userdata, key_buf, 0);
        std::snprintf(key_buf, sizeof(key_buf), "mod.prog.slot.%d.is_here", s);
        host.publish_i64(host.userdata, key_buf, 0);
    }
}

EdenDsmodBool SupportsBuild(const char* build_id) {
    if (!build_id)
        return EDEN_DSMOD_FALSE;
    const std::size_t len = std::strlen(build_id);
    if (len < sizeof(BuildId) * 2)
        return EDEN_DSMOD_FALSE;
    for (std::size_t i = 0; i < sizeof(BuildId); ++i) {
        const int hi = HexVal(build_id[i * 2]);
        const int lo = HexVal(build_id[i * 2 + 1]);
        if (hi < 0 || lo < 0)
            return EDEN_DSMOD_FALSE;
        if (static_cast<u8>((hi << 4) | lo) != BuildId[i])
            return EDEN_DSMOD_FALSE;
    }
    return EDEN_DSMOD_TRUE;
}

void* Create(const EdenDsmodHostApi* host, const char*) {
    try {
        if (!dsmod_sdk::HostAbiMatches(host) || host->title_id != TitleId || !host->is_mapped ||
            !host->read_memory || !host->publish_i64) {
            return nullptr;
        }
        if (std::memcmp(host->build_id, BuildId, sizeof(BuildId)) != 0)
            return nullptr;
        auto* state = new ModuleState{};
        TryLoadRomfsKnp(*state, *host);
        TryLoadItemCatalog(*state, *host);
        if (host->log) {
            host->log(host->userdata, EDEN_DSMOD_LOG_INFO,
                      "OrigamiKing native module initialized (Phase 3)");
        }
        return state;
    } catch (...) {
        return nullptr;
    }
}

void Destroy(void* instance) {
    try {
        delete static_cast<ModuleState*>(instance);
    } catch (...) {
    }
}

void ReadBattleUnits(ModuleState& st, const EdenDsmodHostApi& host, u64 btl_mgr, u64 unit_mgr) {
    constexpr u64 UnitListNodeOffset = 0x10ULL;
    constexpr u64 UnitDataPtrOffset = 0x3800ULL;
    constexpr u64 UnitDataPtrMirrorOffset = 0x3808ULL;
    constexpr u64 UnitHpFloatOffset = 0x4168ULL;
    constexpr u64 UnitHpMaxFloatOffset = 0x416CULL;

    st.btl_phase = "Phase: Battle";
    st.btl_wave_cur = 1;
    st.btl_wave_max = 1;
    st.btl_wave = "Wave 1 / 1";
    st.btl_wave_text = "Wave 1 / 1";
    st.btl_lineup_active = false;
    st.btl_bonus = "--";
    st.btl_lineup_bonus = "Attack Bonus: 1.0x";
    st.btl_has_partner = false;
    st.btl_partner_count = 0;
    for (auto& p : st.btl_partners) p = ModuleState::BattlePartnerSlot{};
    st.btl_partner_name.clear();
    st.btl_group_count = 0;
    for (auto& g : st.btl_groups) g = ModuleState::BattleSpeciesGroup{};

    u64 sub_set = 0;
    if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
            host, btl_mgr + 0x30ULL, &sub_set, sizeof(sub_set)) &&
        sub_set >= 0x10000000ULL) {
        u32 wmax = 0, wcur0 = 0;
        if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, sub_set + 0x170ULL, &wmax, sizeof(wmax)) &&
            dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, sub_set + 0x174ULL, &wcur0, sizeof(wcur0)) &&
            wmax >= 1 && wmax <= 99 && (wcur0 + 1) <= wmax) {
            st.btl_wave_max = static_cast<int>(wmax);
            st.btl_wave_cur = static_cast<int>(wcur0 + 1);
            st.btl_wave = "Wave " + std::to_string(st.btl_wave_cur) + " / " + std::to_string(st.btl_wave_max);
            st.btl_wave_text = st.btl_wave;
        }
    }

    u32 mgr_phase = 0;
    if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
            host, btl_mgr + 0x0e4ULL, &mgr_phase, sizeof(mgr_phase))) {
        if (mgr_phase == 4 || mgr_phase == 6) {
            st.btl_phase = "Phase: Lineup";
        } else if (mgr_phase == 9 || mgr_phase == 10) {
            st.btl_phase = "Phase: Enemy Turn";
        } else {
            st.btl_phase = "Phase: Battle";
        }
    }

    u64 sub_bonus = 0;
    if ((mgr_phase == 7 || mgr_phase == 8 || mgr_phase == 30) &&
        dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
            host, btl_mgr + 0x50ULL, &sub_bonus, sizeof(sub_bonus)) &&
        sub_bonus >= 0x10000000ULL) {
        float bonus_f = 0.0f;
        if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, sub_bonus + 0x2cULL, &bonus_f, sizeof(bonus_f)) &&
            bonus_f > 1.01f && bonus_f <= 10.0f) {
            st.btl_lineup_active = true;
            char bonus_buf[16]{};
            std::snprintf(bonus_buf, sizeof(bonus_buf), "x%.1f", bonus_f);
            st.btl_bonus = bonus_buf;
            char lb_buf[32]{};
            std::snprintf(lb_buf, sizeof(lb_buf), "Attack Bonus: %.1fx", bonus_f);
            st.btl_lineup_bonus = lb_buf;
        }
    }

    // Weapon ring cursor targeting: active in mgr_phase == 7 (first action) or 30 (subsequent actions)
    // regardless of camera view (normal or R3 overhead).
    // Selected action UTF-8 name at *(*(btl_mgr+0x50)+0x80)+0x7c distinguishes Boots (1x4), Hammer (2x2), and healing items.
    bool is_aiming = false;
    double cursor_center_deg = 0.0;
    double half_angle_deg = 14.5;
    double max_radius = 25.0;
    if (mgr_phase == 7 || mgr_phase == 30) {
        u64 sub_28 = 0, sub_50 = 0, d50_80 = 0;
        float cursor_deg = 0.0f;
        if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, btl_mgr + 0x28ULL, &sub_28, 8) &&
            sub_28 >= 0x10000000ULL &&
            dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, sub_28 + 0x10ULL, &cursor_deg, 4)) {
            char wpn_buf[48]{};
            if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, btl_mgr + 0x50ULL, &sub_50, 8) &&
                sub_50 >= 0x10000000ULL &&
                dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, sub_50 + 0x80ULL, &d50_80, 8) &&
                d50_80 >= 0x10000000ULL) {
                dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(host, d50_80 + 0x7cULL, wpn_buf, sizeof(wpn_buf) - 1);
            }
            const std::string_view wpn(wpn_buf);
            // UTF-8 Japanese action names: ハンマー (Hammer), ブーツ (Boots), フラワー (Flower), しっぽ (Tail)
            const bool is_hammer = (wpn.find("\xe3\x83\x8f\xe3\x83\xb3\xe3\x83\x9e\xe3\x83\xbc") != std::string_view::npos);
            const bool is_line_atk = (wpn.find("\xe3\x83\x96\xe3\x83\xbc\xe3\x83\x84") != std::string_view::npos) ||
                                     (wpn.find("\xe3\x83\x95\xe3\x83\xa9\xe3\x83\xaf\xe3\x83\xbc") != std::string_view::npos) ||
                                     (wpn.find("\xe3\x81\x97\xe3\x81\xa3\xe3\x81\xbd") != std::string_view::npos);
            if (is_hammer) {
                is_aiming = true;
                cursor_center_deg = static_cast<double>(cursor_deg);
                half_angle_deg = 29.5;
                max_radius = 16.0;
            } else if (is_line_atk) {
                is_aiming = true;
                cursor_center_deg = static_cast<double>(cursor_deg) + 15.0;
                half_angle_deg = 14.5;
                max_radius = 25.0;
            }
        }
    }
    bool logged_wpn_aim = false;
    (void)logged_wpn_aim;

    const u64 list_head = unit_mgr + 0x08ULL;
    u64 cur_node = 0;
    if (!dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
            host, list_head, &cur_node, sizeof(cur_node))) {
        return;
    }

    u64 prev_node = list_head;
    std::vector<u64> visited;
    std::vector<std::string> group_keys;
    std::vector<std::string> species_ids;
    ModuleState::BattleSpeciesGroup raw_groups[6]{};
    struct EnemyUnitSample { int hp; int hp_max; bool targeted; };
    std::vector<EnemyUnitSample> species_units[6];

    for (int step = 0; step < 32; ++step) {
        if (cur_node < 0x10000000ULL || cur_node == list_head)
            break;
        if (std::find(visited.begin(), visited.end(), cur_node) != visited.end())
            break;
        visited.push_back(cur_node);

        const u64 unit_base = cur_node - UnitListNodeOffset;

        u64 unit_data_ptr = 0;
        u64 unit_data_ptr2 = 0;
        u64 id_ptr = 0;
        u32 data_hp = 0;
        char id_buf[32]{};
        float hp_f = 0.0f;
        float hp_max_f = 0.0f;

        if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, unit_base + UnitDataPtrOffset, &unit_data_ptr, sizeof(unit_data_ptr)) &&
            dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, unit_base + UnitDataPtrMirrorOffset, &unit_data_ptr2, sizeof(unit_data_ptr2)) &&
            unit_data_ptr >= 0x10000000ULL &&
            unit_data_ptr == unit_data_ptr2 &&
            dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, unit_data_ptr, &id_ptr, sizeof(id_ptr)) &&
            dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, unit_data_ptr + 0x30ULL, &data_hp, sizeof(data_hp)) &&
            id_ptr >= 0x10000000ULL &&
            dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, id_ptr, id_buf, sizeof(id_buf) - 1) &&
            dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, unit_base + UnitHpFloatOffset, &hp_f, sizeof(hp_f)) &&
            dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, unit_base + UnitHpMaxFloatOffset, &hp_max_f, sizeof(hp_max_f))) {
            id_buf[sizeof(id_buf) - 1] = '\0';
            const std::string_view unit_id(id_buf);
            const int hp = static_cast<int>(hp_f + 0.5f);
            const int hp_max = static_cast<int>(hp_max_f + 0.5f);

            const bool is_mario = (unit_id == "MAR" || unit_id == "MARIO" || unit_id.rfind("MAR", 0) == 0);
            const bool is_olivia = (unit_id == "BDY" || unit_id == "OLIVIA" ||
                                    unit_id.rfind("BDY", 0) == 0 || unit_id.rfind("ORI", 0) == 0 ||
                                    unit_id.rfind("OLV", 0) == 0);
            const bool is_combat_partner =
                (unit_id == "BOM" || unit_id == "KNP" || unit_id == "KPAJ" ||
                 unit_id == "KMK" || unit_id == "KPA");
            const auto it_def = st.btl_unit_defs.find(std::string(unit_id));
            const bool valid_unit_data =
                (it_def != st.btl_unit_defs.end()) &&
                (it_def->second.base_hp > 1) &&
                (data_hp == static_cast<u32>(it_def->second.base_hp));

            if (is_combat_partner && valid_unit_data && hp > 0) {
                if (!st.btl_has_partner) {
                    st.btl_has_partner = true;
                    st.btl_partner_name = it_def->second.name;
                }
                bool dup_partner = false;
                for (int pi = 0; pi < st.btl_partner_count; ++pi) {
                    if (st.btl_partners[pi].name == it_def->second.name) {
                        dup_partner = true;
                        break;
                    }
                }
                if (!dup_partner && st.btl_partner_count < 2) {
                    st.btl_partners[st.btl_partner_count].name = it_def->second.name;
                    st.btl_partners[st.btl_partner_count].status = "Active";
                    ++st.btl_partner_count;
                }
            }

            const bool is_non_enemy =
                (unit_id.empty() || is_mario || is_olivia || is_combat_partner ||
                 unit_id == "KINOPIO" || unit_id == "NONE" || unit_id == "DUMMY" ||
                 unit_id.rfind("PARTNER", 0) == 0 || unit_id.rfind("CROWD", 0) == 0 ||
                 unit_id.rfind("STAGE", 0) == 0 || unit_id.rfind("OBJ", 0) == 0 ||
                 (it_def != st.btl_unit_defs.end() && it_def->second.is_ally));

            if (!is_non_enemy && valid_unit_data && hp_max_f > 1.0f &&
                hp > 0 && hp_max > 1 && hp <= 9999 && hp_max <= 9999) {
                if (st.cheat_weak_enemies && !it_def->second.is_boss &&
                    st.cur_hp_max > 0 && hp_max <= (st.cur_hp_max / 2) &&
                    hp_f > 1.0f && host.write_memory) {
                    const float one_hp = 1.0f;
                    if (host.write_memory(host.userdata, unit_base + UnitHpFloatOffset, &one_hp, sizeof(one_hp)) != 0) {
                        hp_f = 1.0f;
                    }
                }
                bool is_targeted = false;
                if (is_aiming) {
                    float pos_xz[3]{};
                    if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                            host, unit_base + 0x30ULL, pos_xz, sizeof(pos_xz))) {
                        const double enemy_r = std::hypot(static_cast<double>(pos_xz[0]), static_cast<double>(pos_xz[2]));
                        if (enemy_r > 1.0) {
                            const double enemy_deg = std::atan2(static_cast<double>(pos_xz[0]), -static_cast<double>(pos_xz[2])) *
                                                     (180.0 / 3.14159265358979323846);
                            double diff = std::fmod(enemy_deg - cursor_center_deg + 540.0, 360.0) - 180.0;
                            if (std::abs(diff) <= half_angle_deg && enemy_r <= max_radius) {
                                is_targeted = true;
                            }
                        }
                    }
                }
                ++st.btl_enemy_count;
                const std::string& name = it_def->second.name;
                const bool spiked = it_def->second.spiked;
                const bool flying = it_def->second.flying;
                const bool is_boss = it_def->second.is_boss;

                // Species grouping by unit_id (preserving ring appearance order, up to 6 species)
                int sp_idx = -1;
                for (size_t si = 0; si < species_ids.size(); ++si) {
                    if (species_ids[si] == unit_id) {
                        sp_idx = static_cast<int>(si);
                        break;
                    }
                }
                if (sp_idx < 0 && species_ids.size() < 6) {
                    sp_idx = static_cast<int>(species_ids.size());
                    species_ids.emplace_back(unit_id);
                    auto& grp = raw_groups[sp_idx];
                    grp.visible = true;
                    grp.unit_id = std::string(unit_id);
                    grp.name = name;
                    grp.icon = "module:tok:btl/icon/" + grp.unit_id;
                    for (char ch : name) {
                        if (std::isalnum(static_cast<unsigned char>(ch))) {
                            grp.monogram.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
                            if (grp.monogram.size() >= 2) break;
                        }
                    }
                    if (grp.monogram.empty()) grp.monogram = "?";
                    grp.atk = it_def->second.atk;
                    if (grp.atk > 0) {
                        grp.atk_text = "ATK " + std::to_string(grp.atk);
                    } else {
                        grp.atk_text = "ATK --";
                    }
                    grp.trait_kind = spiked ? 1 : (flying ? 2 : (is_boss ? 3 : 0));
                    if (grp.trait_kind == 1) grp.trait_tag = "Spiked: Hammer / Iron Boots";
                    else if (grp.trait_kind == 2) grp.trait_tag = "Flying: Boots";
                    else if (grp.trait_kind == 3) grp.trait_tag = "Boss: Phase / Pattern";
                    else grp.trait_tag = "Normal: Any Weapon";
                }
                if (sp_idx >= 0) {
                    raw_groups[sp_idx].count += 1;
                    species_units[sp_idx].push_back({hp, hp_max, is_targeted});
                }

                char gkey[64]{};
                std::snprintf(gkey, sizeof(gkey), "%s#%d/%d", id_buf, hp, hp_max);
                const std::string group_key(gkey);

                int slot = -1;
                for (size_t gi = 0; gi < group_keys.size(); ++gi) {
                    if (group_keys[gi] == group_key) {
                        slot = static_cast<int>(gi);
                        break;
                    }
                }
                if (slot < 0 && group_keys.size() < 4) {
                    slot = static_cast<int>(group_keys.size());
                    group_keys.emplace_back(group_key);
                    auto& eg = st.btl_enemies[slot];
                    eg.visible = true;
                    eg.name = name;
                    eg.unit_hp = hp;
                    eg.unit_hp_max = hp_max;
                    eg.badge_kind = spiked ? 1 : (flying ? 2 : 0);
                    eg.counter = spiked ? "Hammer / Iron Boots" : (flying ? "Boots" : "Any Weapon");
                    eg.hint = spiked ? "Avoid normal Boots" : (flying ? "Airborne (Jump/Boots)" : "1x4 Line / 2x2 Box");
                }
                if (slot >= 0) {
                    auto& eg = st.btl_enemies[slot];
                    eg.count += 1;
                    eg.hp += hp;
                    eg.hp_max += hp_max;
                    eg.count_text = "x" + std::to_string(eg.count);
                    char ebuf[48]{};
                    std::snprintf(ebuf, sizeof(ebuf), "%d / %d HP", eg.unit_hp, eg.unit_hp_max);
                    eg.hp_each_text = ebuf;
                    if (eg.count > 1) {
                        char tbuf[48]{};
                        std::snprintf(tbuf, sizeof(tbuf), "Total: %d / %d", eg.hp, eg.hp_max);
                        eg.hp_total_text = tbuf;
                    } else {
                        eg.hp_total_text.clear();
                    }
                }
            }
        }

        u64 links[2]{};
        if (!dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, cur_node, links, sizeof(links))) {
            break;
        }
        u64 next_node = 0;
        if (links[0] != prev_node && links[0] >= 0x10000000ULL && links[0] != cur_node) {
            next_node = links[0];
        } else if (links[1] != prev_node && links[1] >= 0x10000000ULL && links[1] != cur_node) {
            next_node = links[1];
        }
        prev_node = cur_node;
        cur_node = next_node;
    }

    // Finalize species panels: sort units by descending HP and chunk 13+ same-species into groups of 1-12
    int out_panel = 0;
    const int n_species = static_cast<int>(species_ids.size());
    for (int s = 0; s < n_species && out_panel < 6; ++s) {
        auto& uvec = species_units[s];
        std::sort(uvec.begin(), uvec.end(), [](const auto& a, const auto& b) {
            if (a.hp != b.hp) return a.hp > b.hp;
            return a.hp_max > b.hp_max;
        });
        const int total_in_species = static_cast<int>(uvec.size());
        for (int offset = 0; offset < total_in_species && out_panel < 6; offset += 12) {
            const int chunk_n = std::min(12, total_in_species - offset);
            auto& grp = st.btl_groups[out_panel++];
            grp = raw_groups[s];
            grp.count = chunk_n;
            grp.count_text = "x" + std::to_string(chunk_n);
            grp.unit_count = chunk_n;
            for (int u = 0; u < chunk_n; ++u) {
                auto& us = grp.units[u];
                us.visible = true;
                us.targeted = uvec[offset + u].targeted;
                us.cur_hp = uvec[offset + u].hp;
                us.max_hp = std::max(1, uvec[offset + u].hp_max);
                us.hp_pct = std::clamp((us.cur_hp * 100) / us.max_hp, 0, 100);
                if (us.cur_hp * 2 > us.max_hp) us.hp_tier = 0;
                else if (us.cur_hp * 4 >= us.max_hp) us.hp_tier = 1;
                else us.hp_tier = 2;
                us.index_label = (total_in_species > 1) ? ("#" + std::to_string(offset + u + 1)) : "Solo";
                char hbuf[32]{};
                std::snprintf(hbuf, sizeof(hbuf), "%d / %d", us.cur_hp, us.max_hp);
                us.hp_text = hbuf;
            }
        }
    }
    st.btl_group_count = out_panel;
}

constexpr u64 PlayerActorChainMainOffset = 0x186B7D0ULL;
constexpr u64 ActionCountPtrMainOffset = 0x1855650ULL;
constexpr u64 PouchHpOffset = 0x140ULL;
constexpr u64 PouchConfettiOffset = 0x150ULL;
constexpr u64 PouchConfettiMaxOffset = 0x158ULL;

u64 ResolveMarioActor(const EdenDsmodHostApi& host) {
    if (host.main_base == 0 ||
        !dsmod_sdk::InMain(host.main_base, host.main_size,
                           host.main_base + PlayerActorChainMainOffset, sizeof(u64))) {
        return 0;
    }
    auto is_heap_ptr = [](u64 p) {
        return p >= 0x10000000ULL && p < 0x0001000000000000ULL && (p & 0x3ULL) == 0;
    };
    static constexpr u64 kActorHops[] = {0x10ULL, 0x00ULL, 0x08ULL};
    u64 addr = 0;
    if (!dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
            host, host.main_base + PlayerActorChainMainOffset, &addr, sizeof(addr)) ||
        !is_heap_ptr(addr)) {
        return 0;
    }
    for (u64 off : kActorHops) {
        u64 next = 0;
        if (!dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, addr + off, &next, sizeof(next)) ||
            !is_heap_ptr(next)) {
            return 0;
        }
        addr = next;
    }
    return addr;
}

void ApplyCheats(ModuleState& st, const EdenDsmodHostApi& host, u64 pouch_ptr, s32 hp_max) {
    if (!host.write_memory || pouch_ptr == 0)
        return;

    auto is_heap_ptr = [](u64 p) {
        return p >= 0x10000000ULL && p < 0x0001000000000000ULL && (p & 0x3ULL) == 0;
    };

    // 1. One-shot Max HP adjustment (-5, +5, 50/150/300/500, Restore)
    if (hp_max > 0 && (st.pending_hp_max_target > 0 || st.pending_hp_max_delta != 0)) {
        s32 new_max = (st.pending_hp_max_target > 0)
                          ? st.pending_hp_max_target
                          : (hp_max + st.pending_hp_max_delta);
        new_max = std::clamp(new_max, 5, 990);
        st.pending_hp_max_target = 0;
        st.pending_hp_max_delta = 0;
        if (host.write_memory(host.userdata, pouch_ptr + PouchHpMaxOffset, &new_max, sizeof(new_max)) != 0) {
            s32 cur_hp = 0;
            if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                    host, pouch_ptr + PouchHpOffset, &cur_hp, sizeof(cur_hp))) {
                if (new_max > hp_max || cur_hp > new_max) {
                    host.write_memory(host.userdata, pouch_ptr + PouchHpOffset, &new_max, sizeof(new_max));
                }
            }
            hp_max = new_max;
            st.cur_hp_max = new_max;
        }
    }

    // 2. Infinite Health (hp = hp_max)
    if (st.cheat_inf_hp && hp_max > 0) {
        host.write_memory(host.userdata, pouch_ptr + PouchHpOffset, &hp_max, sizeof(hp_max));
    }

    // 3. Infinite Confetti (confetti_paper = confetti_paper_max)
    if (st.cheat_inf_confetti) {
        double cmax = 0.0;
        if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, pouch_ptr + PouchConfettiMaxOffset, &cmax, sizeof(cmax)) &&
            std::isfinite(cmax) && cmax > 0.0) {
            host.write_memory(host.userdata, pouch_ptr + PouchConfettiOffset, &cmax, sizeof(cmax));
        }
    }

    // 4. Infinite Weapon Durability (zero used_endurance & used_break_rate on equipped Boots/Hammers)
    if (st.cheat_inf_durability) {
        auto zero_equip = [&](u64 idx_off) {
            s32 idxs[4]{-1, -1, -1, -1};
            if (!dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                    host, pouch_ptr + idx_off, idxs, sizeof(idxs))) {
                return;
            }
            const s32 zeros[2]{0, 0};
            for (s32 bag_idx : idxs) {
                if (bag_idx >= 0 && bag_idx < MaxBagSlots) {
                    const u64 entry_addr = pouch_ptr + PouchBagOffset + static_cast<u64>(bag_idx) * BagEntryStride;
                    host.write_memory(host.userdata, entry_addr + BagUsedEnduranceOffset, zeros, sizeof(zeros));
                }
            }
        };
        zero_equip(PouchHammerIdxOffset);
        zero_equip(PouchBootsIdxOffset);
    }

    // 5. Action Count = 5 in battle ([main+0x1855650] + 0x24)
    if (st.cheat_actions5 && st.in_battle && host.main_base != 0 &&
        dsmod_sdk::InMain(host.main_base, host.main_size,
                           host.main_base + ActionCountPtrMainOffset, sizeof(u64))) {
        u64 act_ptr = 0;
        if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                host, host.main_base + ActionCountPtrMainOffset, &act_ptr, sizeof(act_ptr)) &&
            is_heap_ptr(act_ptr)) {
            const s32 five = 5;
            host.write_memory(host.userdata, act_ptr + 0x24ULL, &five, sizeof(five));
        }
    }

    // 6 & 7. Overworld Mario actor cheats (Movement Speed & Star Power)
    if (st.is_playable && !st.in_battle &&
        (st.cheat_speed != 0 || st.speed_needs_restore || st.cheat_star || st.star_needs_restore)) {
        const u64 actor = ResolveMarioActor(host);
        if (actor != 0) {
            if (st.cheat_speed != 0 || st.speed_needs_restore) {
                u64 move_ptr = 0;
                if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                        host, actor + 0xDF8ULL, &move_ptr, sizeof(move_ptr)) &&
                    is_heap_ptr(move_ptr)) {
                    static constexpr float kSpeeds[4] = {0.45f, 0.675f, 0.90f, 1.80f};
                    const int sidx = std::clamp(st.cheat_speed, 0, 3);
                    const float vals[2] = {kSpeeds[sidx], kSpeeds[sidx]};
                    if (host.write_memory(host.userdata, move_ptr + 0x44ULL, vals, sizeof(vals)) != 0 &&
                        sidx == 0) {
                        st.speed_needs_restore = false;
                    }
                }
            }
            if (st.cheat_star) {
                // Cheat Slip 07# Inf Star Power: 680F0000 00000001 2B000001 -> u64 0x000000012B000001
                const u32 star_vals[2] = {0x2B000001u, 0x00000001u};
                host.write_memory(host.userdata, actor + 0xE98ULL, star_vals, sizeof(star_vals));
            } else if (st.star_needs_restore) {
                const u32 zero_vals[2] = {0u, 0u};
                if (host.write_memory(host.userdata, actor + 0xE98ULL, zero_vals, sizeof(zero_vals)) != 0) {
                    st.star_needs_restore = false;
                }
            }
        }
    }
}

void Sample(void* instance, const EdenDsmodHostApi* host) {
    static std::atomic_flag error_reported = ATOMIC_FLAG_INIT;
    try {
        if (!instance || !host || !host->publish_i64)
            return;

        auto* st = static_cast<ModuleState*>(instance);
        if (!st->romfs_loaded) {
            TryLoadRomfsKnp(*st, *host);
        }
        if (!st->items_loaded) {
            TryLoadItemCatalog(*st, *host);
        }

        u32 map_id4 = 0;
        st->is_playable = false;
        st->active_world.clear();
        st->active_map.clear();
        if (host->main_base != 0 &&
            dsmod_sdk::InMain(host->main_base, host->main_size,
                              host->main_base + PouchPtrMainOffset, sizeof(u64))) {
            u64 pouch_ptr = 0;
            if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                    *host, host->main_base + PouchPtrMainOffset, &pouch_ptr, sizeof(pouch_ptr)) &&
                pouch_ptr != 0) {
                char world_buf[16]{};
                char map_buf[64]{};
                s32 hp_max = 0;
                dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                    *host, pouch_ptr, world_buf, sizeof(world_buf));
                dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                    *host, pouch_ptr + PouchMapNameOffset, map_buf, sizeof(map_buf));
                dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                    *host, pouch_ptr + PouchHpMaxOffset, &hp_max, sizeof(hp_max));
                world_buf[15] = '\0';
                map_buf[63] = '\0';
                st->active_world = world_buf;
                st->active_map = map_buf;
                map_id4 = dsmod_sdk::Le32(reinterpret_cast<const u8*>(map_buf));

                const bool valid_world = (world_buf[0] == 'W' && world_buf[1] >= '0' &&
                                          world_buf[1] <= '7' && world_buf[2] == '\0');
                const bool valid_map =
                    (map_buf[0] != '\0' && !ContainsAsciiI(st->active_map, "title") &&
                     !ContainsAsciiI(st->active_map, "boot") &&
                     !ContainsAsciiI(st->active_map, "opening") &&
                     (MapStringToZone(st->active_map) >= 0 ||
                      (map_buf[0] == 'W' && map_buf[1] >= '0' && map_buf[1] <= '7')));
                const bool w0_ok = (!st->opt_standby_cutscenes || st->active_world != "W0" || st->w0_playable);
                st->is_playable = (hp_max > 0 && valid_world && valid_map && w0_ok);
                if (st->is_playable && hp_max > 0) {
                    st->cur_hp_max = hp_max;
                    if (st->session_start_hp_max == 0) {
                        st->session_start_hp_max = hp_max;
                    }
                }

                // Read wld::btl::Manager -> wld::btl::unit::Manager intrusive unit list (+0x08/+0x10)
                st->in_battle = false;
                st->btl_enemy_count = 0;
                st->btl_group_count = 0;
                st->btl_partner_count = 0;
                for (auto& p : st->btl_partners)
                    p = ModuleState::BattlePartnerSlot{};
                for (auto& g : st->btl_groups)
                    g = ModuleState::BattleSpeciesGroup{};
                for (auto& eg : st->btl_enemies)
                    eg = ModuleState::ActiveEnemyGroup{};
                u64 btl_mgr = 0;
                u64 unit_mgr = 0;
                if (hp_max > 0 && valid_world && valid_map &&
                    host->main_size > BtlMgrPtrMainOffset + sizeof(u64)) {
                    if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                            *host, host->main_base + BtlMgrPtrMainOffset, &btl_mgr, sizeof(btl_mgr)) &&
                        btl_mgr >= 0x10000000ULL &&
                        dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                            *host, btl_mgr + 0x80ULL, &unit_mgr, sizeof(unit_mgr)) &&
                        unit_mgr >= 0x10000000ULL) {
                        const u64 list_head = unit_mgr + 0x08ULL;
                        u64 first_node = 0;
                        if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                                *host, list_head, &first_node, sizeof(first_node)) &&
                            first_node >= 0x10000000ULL && first_node != list_head) {
                            st->in_battle = true;
                            ReadBattleUnits(*st, *host, btl_mgr, unit_mgr);
                        }
                    }
                }

                s32 toads_total = 0;
                if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                        *host, pouch_ptr + PouchToadsTotalOffset, &toads_total,
                        sizeof(toads_total)) &&
                    toads_total >= 0) {
                    st->toads_total = toads_total;
                    if (!st->logged_ready && host->log) {
                        st->logged_ready = true;
                        host->log(host->userdata, EDEN_DSMOD_LOG_INFO,
                                  "OrigamiKing native module: Pouch read active");
                    }
                }
                ReadEquipment(*st, *host, pouch_ptr);
                ReadPartner(*st, *host, pouch_ptr);
                ApplyCheats(*st, *host, pouch_ptr, hp_max);
            }
        }

        if (host->main_base != 0 &&
            dsmod_sdk::InMain(host->main_base, host->main_size,
                              host->main_base + SwitchMgrPtrMainOffset, sizeof(u64))) {
            u64 sw_mgr = 0;
            if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                    *host, host->main_base + SwitchMgrPtrMainOffset, &sw_mgr, sizeof(sw_mgr)) &&
                sw_mgr != 0) {
                u64 hdr[10]{};
                if (dsmod_sdk::ReadGuest<dsmod_sdk::MissingIsMapped::Reject>(
                        *host, sw_mgr, hdr, sizeof(hdr))) {
                    const u64 gs_p1 = hdr[2];
                    const u64 gs_sz = hdr[3];
                    const u64 gf_p1 = hdr[7];
                    const u64 gf_sz = hdr[8];
                    const u64 tick = host->get_tick ? host->get_tick(host->userdata) : 0;
                    const bool changed = (gs_sz != st->last_gs_size) || (gf_sz != st->last_gf_size) ||
                                         (map_id4 != st->last_map_id4);
                    const bool due = !st->has_scan || (tick >= st->last_scan_tick + ScanIntervalTicks);
                    if (gs_sz > 0 && gf_sz > 0 && gs_p1 != 0 && gf_p1 != 0 && (changed || due)) {
                        ScanSwitchTables(*st, *host, gs_p1, gs_sz, gf_p1, gf_sz);
                        st->last_scan_tick = tick;
                        st->last_gs_size = gs_sz;
                        st->last_gf_size = gf_sz;
                        st->last_map_id4 = map_id4;
                    }
                }
            }
        }

        PublishOutputs(*st, *host);
    } catch (...) {
        if (!error_reported.test_and_set() && host && host->log) {
            host->log(host->userdata, EDEN_DSMOD_LOG_ERROR,
                      "OrigamiKing DSMod sample callback threw an exception");
        }
    }
}

void Tick(void*, const EdenDsmodHostApi*) {}

void Configure(void*, const EdenDsmodHostExtensions* host_ext) {
    if (host_ext && host_ext->version == EDEN_DSMOD_EXT_VERSION &&
        host_ext->abi_hash == EDEN_DSMOD_EXT_HASH &&
        host_ext->struct_size >= sizeof(EdenDsmodHostExtensions)) {
        tok::tex::SetAstcDecoder(host_ext->userdata, host_ext->decode_astc);
    }
}

EdenDsmodBool OnAction(void* instance, const char* action, int64_t arg) {
    if (!instance || !action)
        return EDEN_DSMOD_FALSE;
    auto* st = static_cast<ModuleState*>(instance);
    const std::string_view act{action};
    if (act == "toggle_unvisited") {
        st->opt_show_unvisited = !st->opt_show_unvisited;
        st->has_scan = false;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "toggle_spoiler") {
        st->opt_spoiler_safe = !st->opt_spoiler_safe;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "toggle_dmg") {
        st->opt_show_dmg = !st->opt_show_dmg;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "toggle_cutscene") {
        st->opt_standby_cutscenes = !st->opt_standby_cutscenes;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_speed") {
        const int next = std::clamp(static_cast<int>(arg), 0, 3);
        if (st->cheat_speed != 0 && next == 0) {
            st->speed_needs_restore = true;
        }
        st->cheat_speed = next;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_toggle_star") {
        if (st->cheat_star) {
            st->star_needs_restore = true;
        }
        st->cheat_star = !st->cheat_star;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_toggle_inf_hp") {
        st->cheat_inf_hp = !st->cheat_inf_hp;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_toggle_inf_confetti") {
        st->cheat_inf_confetti = !st->cheat_inf_confetti;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_hp_delta") {
        st->pending_hp_max_delta += static_cast<s32>(arg);
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_hp_set") {
        st->pending_hp_max_target = static_cast<s32>(arg);
        st->pending_hp_max_delta = 0;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_hp_restore") {
        if (st->session_start_hp_max > 0) {
            st->pending_hp_max_target = st->session_start_hp_max;
            st->pending_hp_max_delta = 0;
        }
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_toggle_weak") {
        st->cheat_weak_enemies = !st->cheat_weak_enemies;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_toggle_actions5") {
        st->cheat_actions5 = !st->cheat_actions5;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_toggle_durability") {
        st->cheat_inf_durability = !st->cheat_inf_durability;
        return EDEN_DSMOD_TRUE;
    }
    if (act == "cheat_reset_all") {
        if (st->cheat_speed != 0) {
            st->speed_needs_restore = true;
        }
        if (st->cheat_star) {
            st->star_needs_restore = true;
        }
        st->cheat_speed = 0;
        st->cheat_star = false;
        st->cheat_inf_hp = false;
        st->cheat_inf_confetti = false;
        st->cheat_weak_enemies = false;
        st->cheat_actions5 = false;
        st->cheat_inf_durability = false;
        if (st->session_start_hp_max > 0 && st->cur_hp_max != st->session_start_hp_max) {
            st->pending_hp_max_target = st->session_start_hp_max;
            st->pending_hp_max_delta = 0;
        }
        return EDEN_DSMOD_TRUE;
    }
    if (act == "map_select_region") {
        if (arg >= 0 && arg <= 6) {
            st->map_selected_region = static_cast<int>(arg);
            st->map_selected_zone = -1;
            st->map_follow = false;
            st->map_zoom_idx = 0;
            return EDEN_DSMOD_TRUE;
        }
        return EDEN_DSMOD_FALSE;
    }
    if (act == "map_zoom_in") {
        if (st->map_follow && st->map_zoom_idx == 0) {
            st->map_zoom_idx = 2;
        } else if (st->map_zoom_idx < 2) {
            st->map_zoom_idx++;
        }
        return EDEN_DSMOD_TRUE;
    }
    if (act == "map_zoom_out") {
        if (st->map_follow) {
            if (st->map_zoom_idx >= 2) {
                st->map_zoom_idx = 1;
            } else {
                st->map_follow = false;
                st->map_zoom_idx = 0;
            }
        } else if (st->map_zoom_idx > 0) {
            st->map_zoom_idx--;
        }
        return EDEN_DSMOD_TRUE;
    }
    if (act == "map_toggle_follow") {
        st->map_follow = !st->map_follow;
        if (!st->map_follow) {
            st->map_zoom_idx = 0;
        }
        return EDEN_DSMOD_TRUE;
    }
    if (act == "prog_select_region") {
        if (arg >= 0 && arg <= 6) {
            st->prog_selected_region = static_cast<int>(arg);
            return EDEN_DSMOD_TRUE;
        }
        return EDEN_DSMOD_FALSE;
    }
    if (act == "map_select_pin") {
        const int cur_region = WorldCodeToRegion(st->active_world);
        const int active_region = (st->map_selected_region >= 1 && st->map_selected_region <= 6)
                                      ? st->map_selected_region
                                      : ((cur_region >= 1 && cur_region <= 6) ? cur_region : 1);
        int reg_zones[11]{};
        const int cnt = CollectRegionZones(active_region, reg_zones, 11);
        if (arg >= 0 && arg < cnt) {
            st->map_selected_zone = reg_zones[arg];
            return EDEN_DSMOD_TRUE;
        }
        return EDEN_DSMOD_FALSE;
    }
    return EDEN_DSMOD_FALSE;
}

const char* ResolveMapSheetPath(std::string_view sheet) {
    if (sheet == "W1") return "ui/menu/SheetMap_W1.bfres.zst";
    if (sheet == "W2") return "ui/menu/SheetMap_W2.bfres.zst";
    if (sheet == "W3") return "ui/menu/SheetMap_W3.bfres.zst";
    if (sheet == "W4") return "ui/menu/SheetMap_W4.bfres.zst";
    if (sheet == "W5") return "ui/menu/SheetMap_W5.bfres.zst";
    if (sheet == "W6_1") return "ui/menu/SheetMap_W6_1.bfres.zst";
    if (sheet == "W6_2" || sheet == "W6") return "ui/menu/SheetMap_W6_2.bfres.zst";
    if (sheet == "pointer") return "ui/menu/SheetMap_Pointer.bfres.zst";
    if (sheet == "info") return "ui/menu/SheetMap_Info.bfres.zst";
    return nullptr;
}

void BlitOverlayRgbaScaled(tok::tex::Image& dst, const tok::tex::Image& src, int dx, int dy,
                           int dw, int dh) {
    if (dst.rgba.empty() || src.rgba.empty() || dw <= 0 || dh <= 0)
        return;
    for (int py = 0; py < dh; ++py) {
        const int ty = dy + py;
        if (ty < 0 || ty >= static_cast<int>(dst.h))
            continue;
        const u32 sy = static_cast<u32>((static_cast<u64>(py) * src.h) / static_cast<u64>(dh));
        for (int px = 0; px < dw; ++px) {
            const int tx = dx + px;
            if (tx < 0 || tx >= static_cast<int>(dst.w))
                continue;
            const u32 sx = static_cast<u32>((static_cast<u64>(px) * src.w) / static_cast<u64>(dw));
            const size_t si = (static_cast<size_t>(sy) * src.w + sx) * 4;
            const size_t di = (static_cast<size_t>(ty) * dst.w + tx) * 4;
            const u32 sa = src.rgba[si + 3];
            if (sa == 0)
                continue;
            if (sa == 255) {
                dst.rgba[di + 0] = src.rgba[si + 0];
                dst.rgba[di + 1] = src.rgba[si + 1];
                dst.rgba[di + 2] = src.rgba[si + 2];
                dst.rgba[di + 3] = 255;
            } else {
                const u32 inv = 255 - sa;
                dst.rgba[di + 0] = static_cast<u8>((src.rgba[si + 0] * sa + dst.rgba[di + 0] * inv) / 255);
                dst.rgba[di + 1] = static_cast<u8>((src.rgba[si + 1] * sa + dst.rgba[di + 1] * inv) / 255);
                dst.rgba[di + 2] = static_cast<u8>((src.rgba[si + 2] * sa + dst.rgba[di + 2] * inv) / 255);
                dst.rgba[di + 3] = static_cast<u8>(std::min<u32>(255, sa + (dst.rgba[di + 3] * inv) / 255));
            }
        }
    }
}

std::string ResolvePosBoneName(std::string_view code) {
    if (code == "W3G2") return "Pos_G2_Desert";
    if (code == "W3C2") return "Pos_G2_DesertRuin";
    if (code == "W3_WEST") return "Pos_G2_RuinLeft";
    if (code == "W3_EAST") return "Pos_G2_RuinRight";
    if (code == "W3_FWEST") return "Pos_G2_OasisLeft";
    if (code == "W3_FEAST") return "Pos_G2_OasisRight";
    if (code == "W4C2") return "Pos_C2";
    if (code == "W4_DIAM") return "Pos_G2";
    if (code == "W4_SPADE") return "Pos_G1_Spade";
    if (code == "W4_CLUB") return "Pos_G1_Clover";
    if (code == "W4_MOON") return "Pos_G1_Moon";
    if (code == "W4_MUSH") return "Pos_G1_Kinoko";
    if (code == "W4_BONE") return "Pos_G1_Dokuro";
    if (code == "W4_HEART") return "Pos_G1_Heart";
    if (code.size() >= 4 && code[2] != '_')
        return std::string("Pos_") + std::string(code.substr(2));
    return {};
}

std::string_view ResolveSheetTexAlias(std::string_view sheet, std::string_view mat_tex) {
    if (sheet == "W1") {
        if (mat_tex == "G1_Back") return "W1_S1_2_02";
        if (mat_tex == "G1_2_Back") return "W1_S1_2_01";
        if (mat_tex == "C1_1_Back") return "W1_S1";
        if (mat_tex == "G3_4_Back") return "W1_S3_4";
        if (mat_tex == "G5_Back") return "W1_S5";
        if (mat_tex == "G6_Back") return "W1_S6";
    } else if (sheet == "W3") {
        if (mat_tex == "Route_G1") return "Route";
    } else if (sheet == "W4") {
        if (mat_tex == "Oubutawa") return "Oubusima";
        if (mat_tex == "Route01") return "Route_G1";
        if (mat_tex == "Route02") return "Route_G2";
        if (mat_tex == "Route03") return "Route_G3";
        if (mat_tex == "Route04") return "Route_G5";
        if (mat_tex == "Nami") return "Nami01";
        if (mat_tex == "Kumo") return "Kumo_01";
        if (mat_tex == "Kumo02") return "Kumo_02";
    } else if (sheet == "W6_2" || sheet == "W6" || sheet == "W6_1") {
        if (mat_tex == "Shiro") return "Shiro_ori";
    }
    return {};
}

void RecordBfresNodeCoords(ModuleState& st, int region, const tok::lyt::MapLayout& lyt,
                           float out_w, float out_h, float back_sx, float back_sy,
                           float fit_scale, float shift_x, float shift_y) {
    if (region < 1 || region > 6 || out_w <= 0.0f || out_h <= 0.0f)
        return;
    for (int z = 0; z < kZoneCount; ++z) {
        if (kZones[z].region != region)
            continue;
        const std::string want = ResolvePosBoneName(kZones[z].code);
        if (want.empty())
            continue;
        for (const auto& nd : lyt.nodes) {
            if (nd.name == want) {
                const double nx = 0.5 + (static_cast<double>(nd.wx / back_sx) * fit_scale + shift_x) / out_w;
                const double ny = 0.5 + (static_cast<double>(-nd.wy / back_sy) * fit_scale + shift_y) / out_h;
                st.bfres_zone_pos[z].valid = true;
                st.bfres_zone_pos[z].x = std::clamp(nx, 0.04, 0.96);
                st.bfres_zone_pos[z].y = std::clamp(ny, 0.04, 0.96);
                break;
            }
        }
    }
}

bool CompositeRegionMap(ModuleState& st, const std::vector<u8>& bfres, std::string_view sheet,
                        tok::tex::Image& out) {
    const char* back_tex = nullptr;
    int region = 0;
    if (sheet == "W1") { back_tex = "W1_Back"; region = 1; }
    else if (sheet == "W2") { back_tex = "W2_Back"; region = 2; }
    else if (sheet == "W3") { back_tex = "W3_Back"; region = 3; }
    else if (sheet == "W4") { back_tex = "W4_Back"; region = 4; }
    else if (sheet == "W5") { back_tex = "W5_Back"; region = 5; }
    else if (sheet == "W6_2" || sheet == "W6" || sheet == "W6_1") { back_tex = "W6_Back"; region = 6; }
    else return false;

    if (!tok::tex::BfresBntxDecode(bfres, back_tex, out) || out.rgba.empty())
        return false;

    tok::lyt::MapLayout lyt;
    if (!tok::lyt::ParseMapLayout(bfres, lyt))
        return true;

    float back_sx = 1.0f;
    float back_sy = 1.0f;
    for (const auto& sp : lyt.sprites) {
        if (sp.bone_name == "Back" && std::abs(sp.sx) > 0.1f && std::abs(sp.sy) > 0.1f) {
            back_sx = std::abs(sp.sx);
            back_sy = std::abs(sp.sy);
            break;
        }
    }

    const float cx = static_cast<float>(out.w) * 0.5f;
    const float cy = static_cast<float>(out.h) * 0.5f;

    struct DecodedOverlay {
        float wx_rel{0.0f};
        float wy_rel{0.0f};
        float dw0{0.0f};
        float dh0{0.0f};
        tok::tex::Image img;
    };
    std::vector<DecodedOverlay> overlays;
    overlays.reserve(lyt.sprites.size());

    float min_rx = 1e9f, max_rx = -1e9f, min_ry = 1e9f, max_ry = -1e9f;
    auto expand_box = [&](float x0, float y0, float x1, float y1) {
        min_rx = std::min(min_rx, x0);
        max_rx = std::max(max_rx, x1);
        min_ry = std::min(min_ry, y0);
        max_ry = std::max(max_ry, y1);
    };

    for (const auto& sp : lyt.sprites) {
        if (sp.tex_name == "DummyTexture" || sp.tex_name == back_tex ||
            sp.tex_name == "Back" || sp.tex_name == "Pos" ||
            sp.tex_name == "Position" || sp.tex_name == "Comp") {
            continue;
        }
        // Skip Tape ribbons and alternate "_b" route variants
        if (sp.tex_name.find("_Tape_") != std::string::npos)
            continue;
        if (sp.tex_name.size() > 2 && sp.tex_name.substr(sp.tex_name.size() - 2) == "_b")
            continue;

        // Skip W3's single-tile Route_G1 atlas (drawn procedurally between W3 nodes below)
        if (sheet == "W3" && sp.tex_name == "Route_G1")
            continue;
        // Skip the 3 unpinned bottom-left Great Sea islands in W4
        if (sheet == "W4" &&
            (sp.bone_name == "Sima_G1_Hammer" || sp.bone_name == "Sima_G1_Hatena" ||
             sp.bone_name == "Sima_G1_Ring")) {
            continue;
        }

        tok::tex::Image ov;
        bool decoded = tok::tex::BfresBntxDecode(bfres, sp.tex_name, ov);
        if (!decoded) {
            const std::string_view alias = ResolveSheetTexAlias(sheet, sp.tex_name);
            if (!alias.empty())
                decoded = tok::tex::BfresBntxDecode(bfres, alias, ov);
        }
        if (!decoded || ov.rgba.empty() || ov.w <= 0 || ov.h <= 0)
            continue;

        const float base_w = (sp.w > 0.0f) ? sp.w : static_cast<float>(ov.w);
        const float base_h = (sp.h > 0.0f) ? sp.h : static_cast<float>(ov.h);
        const float raw_dw = (std::abs(sp.sx) > 10.0f) ? std::abs(sp.sx) : (base_w * std::abs(sp.sx));
        const float raw_dh = (std::abs(sp.sy) > 10.0f) ? std::abs(sp.sy) : (base_h * std::abs(sp.sy));
        const float dw0 = raw_dw / back_sx;
        const float dh0 = raw_dh / back_sy;
        float wx_rel = sp.wx / back_sx;
        float wy_rel = -sp.wy / back_sy;
        if (sheet == "W1") {
            if (sp.bone_name == "Back2_G1") {
                wy_rel -= 130.0f;
            }
        }

        const bool is_decor = (sheet == "W4") &&
            (sp.bone_name.rfind("Sakana", 0) == 0 || sp.bone_name.rfind("Ika", 0) == 0 ||
             sp.bone_name.rfind("Nami", 0) == 0 || sp.bone_name.rfind("Puku", 0) == 0 ||
             sp.bone_name.rfind("Kumo", 0) == 0 || sp.bone_name == "Sora");

        int ox0 = ov.w, oy0 = ov.h, ox1 = -1, oy1 = -1;
        if (!is_decor) {
            for (int y = 0; y < ov.h; ++y) {
                const u8* row = ov.rgba.data() + static_cast<size_t>(y) * ov.w * 4;
                for (int x = 0; x < ov.w; ++x) {
                    if (row[x * 4 + 3] >= 24) {
                        if (x < ox0) ox0 = x;
                        if (x > ox1) ox1 = x;
                        if (y < oy0) oy0 = y;
                        if (y > oy1) oy1 = y;
                    }
                }
            }
        }
        if (ox1 >= ox0 && oy1 >= oy0) {
            const float inv_w = 1.0f / static_cast<float>(ov.w);
            const float inv_h = 1.0f / static_cast<float>(ov.h);
            expand_box(wx_rel + (static_cast<float>(ox0) * inv_w - 0.5f) * dw0,
                       wy_rel + (static_cast<float>(oy0) * inv_h - 0.5f) * dh0,
                       wx_rel + (static_cast<float>(ox1 + 1) * inv_w - 0.5f) * dw0,
                       wy_rel + (static_cast<float>(oy1 + 1) * inv_h - 0.5f) * dh0);
        }

        overlays.push_back(DecodedOverlay{wx_rel, wy_rel, dw0, dh0, std::move(ov)});
    }

    for (int z = 0; z < kZoneCount; ++z) {
        if (kZones[z].region != region)
            continue;
        const std::string want = ResolvePosBoneName(kZones[z].code);
        if (want.empty())
            continue;
        for (const auto& nd : lyt.nodes) {
            if (nd.name == want) {
                const float px_rel = nd.wx / back_sx;
                const float py_rel = -nd.wy / back_sy;
                expand_box(px_rel - 24.0f, py_rel - 24.0f, px_rel + 24.0f, py_rel + 24.0f);
                break;
            }
        }
    }

    float fit_scale = 1.0f;
    float shift_x = 0.0f;
    float shift_y = 0.0f;
    if (max_rx > min_rx && max_ry > min_ry) {
        constexpr float kMarginX = 18.0f;
        constexpr float kMarginTop = 18.0f;
        constexpr float kMarginBot = 36.0f;
        const float safe_x0 = -cx + kMarginX;
        const float safe_x1 = cx - kMarginX;
        const float safe_y0 = -cy + kMarginTop;
        const float safe_y1 = cy - kMarginBot;
        if (min_rx < safe_x0 || max_rx > safe_x1 || min_ry < safe_y0 || max_ry > safe_y1) {
            const float span_x = std::max(1.0f, max_rx - min_rx);
            const float span_y = std::max(1.0f, max_ry - min_ry);
            fit_scale = std::min(1.0f, std::min((safe_x1 - safe_x0) / span_x, (safe_y1 - safe_y0) / span_y));
            const float mid_rx = 0.5f * (min_rx + max_rx) * fit_scale;
            const float mid_ry = 0.5f * (min_ry + max_ry) * fit_scale;
            const float safe_cx = 0.5f * (safe_x0 + safe_x1);
            const float safe_cy = 0.5f * (safe_y0 + safe_y1);
            shift_x = safe_cx - mid_rx;
            shift_y = safe_cy - mid_ry;
        }
    }

    RecordBfresNodeCoords(st, region, lyt, static_cast<float>(out.w), static_cast<float>(out.h),
                          back_sx, back_sy, fit_scale, shift_x, shift_y);

    for (const auto& ov : overlays) {
        const int dw = std::max(1, static_cast<int>(std::lround(ov.dw0 * fit_scale)));
        const int dh = std::max(1, static_cast<int>(std::lround(ov.dh0 * fit_scale)));
        const int dx = static_cast<int>(std::lround(cx + ov.wx_rel * fit_scale + shift_x - dw * 0.5f));
        const int dy = static_cast<int>(std::lround(cy + ov.wy_rel * fit_scale + shift_y - dh * 0.5f));
        BlitOverlayRgbaScaled(out, ov.img, dx, dy, dw, dh);
    }

    if (sheet == "W3") {
        auto draw_seg = [&](int x0, int y0, int x1, int y1) {
            const int min_x = std::min(x0, x1);
            const int max_x = std::max(x0, x1);
            const int min_y = std::min(y0, y1);
            const int max_y = std::max(y0, y1);
            auto fill_rect = [&](int rx0, int ry0, int rx1, int ry1, u8 r, u8 g, u8 b) {
                rx0 = std::max(0, rx0);
                ry0 = std::max(0, ry0);
                rx1 = std::min(out.w - 1, rx1);
                ry1 = std::min(out.h - 1, ry1);
                for (int py = ry0; py <= ry1; ++py) {
                    u8* row = out.rgba.data() + static_cast<size_t>(py) * out.w * 4;
                    for (int px = rx0; px <= rx1; ++px) {
                        row[px * 4 + 0] = r;
                        row[px * 4 + 1] = g;
                        row[px * 4 + 2] = b;
                        row[px * 4 + 3] = 255;
                    }
                }
            };
            fill_rect(min_x - 6, min_y - 6, max_x + 6, max_y + 6, 36, 30, 22);
            fill_rect(min_x - 4, min_y - 4, max_x + 4, max_y + 4, 230, 200, 64);
        };
        auto pt_of = [&](std::string_view code, int& px, int& py) -> bool {
            const int z = FindZoneByCode(code);
            if (z < 0 || !st.bfres_zone_pos[z].valid)
                return false;
            px = static_cast<int>(std::lround(st.bfres_zone_pos[z].x * out.w));
            py = static_cast<int>(std::lround(st.bfres_zone_pos[z].y * out.h));
            return true;
        };
        auto ortho_link = [&](std::string_view a, std::string_view b, bool horiz_first) {
            int x0, y0, x1, y1;
            if (!pt_of(a, x0, y0) || !pt_of(b, x1, y1))
                return;
            if (horiz_first) {
                draw_seg(x0, y0, x1, y0);
                draw_seg(x1, y0, x1, y1);
            } else {
                draw_seg(x0, y0, x0, y1);
                draw_seg(x0, y1, x1, y1);
            }
        };
        ortho_link("W3G1", "W3C1", false);
        ortho_link("W3C1", "W3G2", false);
        ortho_link("W3G2", "W3C2", true);
        ortho_link("W3C2", "W3C4", false);
        ortho_link("W3C4", "W3G3", false);
        ortho_link("W3_WEST", "W3C2", true);
        ortho_link("W3C2", "W3_EAST", true);
        ortho_link("W3_FWEST", "W3G3", true);
        ortho_link("W3G3", "W3_FEAST", true);
        ortho_link("W3G2", "W3C3", true);
    }
    return true;
}

EdenDsmodBool LoadImage(void* instance, const EdenDsmodHostApi* host, const char* key,
                        void* receiver, EdenDsmodImageSink sink) {
    try {
        if (!instance || !host || !key || !receiver || !sink)
            return EDEN_DSMOD_FALSE;

        constexpr std::string_view kItemPrefix = "module:tok:item/";
        constexpr std::string_view kStatusPrefix = "module:tok:status/";
        constexpr std::string_view kBtlIconPrefix = "module:tok:btl/icon/";
        constexpr std::string_view kMapPrefix = "module:tok:map/";
        constexpr std::string_view kCmnPrefix = "module:tok:cmn/";
        constexpr std::string_view kUiPrefix = "module:tok:ui/";
        constexpr std::string_view kTitlePrefix = "module:tok:title/";
        const std::string_view sv{key};
        auto* st = static_cast<ModuleState*>(instance);

        tok::tex::Image img;
        if (sv.size() > kItemPrefix.size() && sv.substr(0, kItemPrefix.size()) == kItemPrefix) {
            const std::string_view tex_name = sv.substr(kItemPrefix.size());
            std::lock_guard<std::mutex> lock(st->asset_mutex);
            if (!st->item_icon_tried) {
                st->item_icon_tried = true;
                ReadZstdRomfs(*host, "ui/ItemIcon.bntx.zst", 8 * 1024 * 1024, 16 * 1024 * 1024,
                              st->item_icon_bntx);
            }
            if (st->item_icon_bntx.empty())
                return EDEN_DSMOD_FALSE;
            if (!tok::tex::BntxDecode(st->item_icon_bntx, tex_name, img) || img.rgba.empty() ||
                img.w == 0 || img.h == 0) {
                return EDEN_DSMOD_FALSE;
            }
        } else if (sv.size() > kStatusPrefix.size() &&
                   sv.substr(0, kStatusPrefix.size()) == kStatusPrefix) {
            const std::string_view tex_name = sv.substr(kStatusPrefix.size());
            std::lock_guard<std::mutex> lock(st->asset_mutex);
            if (!st->sheet_status_tried) {
                st->sheet_status_tried = true;
                ReadZstdRomfs(*host, "ui/menu/SheetStatus.bfres.zst", 8 * 1024 * 1024,
                              16 * 1024 * 1024, st->sheet_status_bfres);
            }
            if (st->sheet_status_bfres.empty())
                return EDEN_DSMOD_FALSE;
            if (!tok::tex::BfresBntxDecode(st->sheet_status_bfres, tex_name, img) ||
                img.rgba.empty() || img.w == 0 || img.h == 0) {
                return EDEN_DSMOD_FALSE;
            }
        } else if (sv.size() > kBtlIconPrefix.size() &&
                   sv.substr(0, kBtlIconPrefix.size()) == kBtlIconPrefix) {
            const std::string_view unit_id = sv.substr(kBtlIconPrefix.size());
            std::string_view tex_name = unit_id;
            if (unit_id == "BOM") tex_name = "Party_BOM";
            else if (unit_id == "KPA") tex_name = "P_KPA";
            std::lock_guard<std::mutex> lock(st->asset_mutex);
            if (!st->sheet_status_tried) {
                st->sheet_status_tried = true;
                ReadZstdRomfs(*host, "ui/menu/SheetStatus.bfres.zst", 8 * 1024 * 1024,
                              16 * 1024 * 1024, st->sheet_status_bfres);
            }
            if (st->sheet_status_bfres.empty() ||
                !tok::tex::BfresBntxDecode(st->sheet_status_bfres, tex_name, img) ||
                img.rgba.empty() || img.w == 0 || img.h == 0) {
                return EDEN_DSMOD_FALSE;
            }
        } else if (sv.size() > kMapPrefix.size() &&
                   sv.substr(0, kMapPrefix.size()) == kMapPrefix) {
            const std::string_view rest = sv.substr(kMapPrefix.size());
            const size_t slash = rest.find('/');
            if (slash == std::string_view::npos || slash == 0 || slash + 1 >= rest.size())
                return EDEN_DSMOD_FALSE;
            std::string_view sheet = rest.substr(0, slash);
            std::string_view tex_name = rest.substr(slash + 1);
            bool has_zoom = false;
            double zoom_val = 1.0, zoom_vx0 = 0.0, zoom_vy0 = 0.0;
            if (sheet == "composite") {
                std::string_view reg_tok = tex_name;
                const size_t zslash = tex_name.find('/');
                if (zslash != std::string_view::npos) {
                    reg_tok = tex_name.substr(0, zslash);
                    const std::string_view zpart = tex_name.substr(zslash + 1);
                    int zp = 100, xm = 0, ym = 0;
                    if (!zpart.empty() && zpart[0] == 'z' &&
                        std::sscanf(std::string(zpart).c_str(), "z%d_%d_%d", &zp, &xm, &ym) == 3 &&
                        zp > 100) {
                        has_zoom = true;
                        zoom_val = static_cast<double>(zp) / 100.0;
                        zoom_vx0 = static_cast<double>(xm) / 1000.0;
                        zoom_vy0 = static_cast<double>(ym) / 1000.0;
                    }
                }
                if (reg_tok == "w1" || reg_tok == "W1") sheet = "W1";
                else if (reg_tok == "w2" || reg_tok == "W2") sheet = "W2";
                else if (reg_tok == "w3" || reg_tok == "W3") sheet = "W3";
                else if (reg_tok == "w4" || reg_tok == "W4") sheet = "W4";
                else if (reg_tok == "w5" || reg_tok == "W5") sheet = "W5";
                else if (reg_tok == "w6" || reg_tok == "W6") sheet = "W6_2";
                else return EDEN_DSMOD_FALSE;
                tex_name = "composite";
            }
            const char* romfs_path = ResolveMapSheetPath(sheet);
            if (!romfs_path)
                return EDEN_DSMOD_FALSE;

            std::lock_guard<std::mutex> lock(st->asset_mutex);
            ModuleState::BfresCacheEntry* found = nullptr;
            for (auto& e : st->map_bfres_cache) {
                if (e.sheet == sheet) {
                    e.last_use = ++st->map_cache_seq;
                    found = &e;
                    break;
                }
            }
            if (!found) {
                std::vector<u8> raw;
                if (!ReadZstdRomfs(*host, romfs_path, 12 * 1024 * 1024, 24 * 1024 * 1024, raw) ||
                    raw.empty()) {
                    return EDEN_DSMOD_FALSE;
                }
                if (st->map_bfres_cache.size() >= ModuleState::kMapBfresCacheCap) {
                    auto oldest = std::min_element(
                        st->map_bfres_cache.begin(), st->map_bfres_cache.end(),
                        [](const auto& a, const auto& b) { return a.last_use < b.last_use; });
                    *oldest = ModuleState::BfresCacheEntry{
                        std::string(sheet), std::move(raw), ++st->map_cache_seq};
                    found = &(*oldest);
                } else {
                    st->map_bfres_cache.push_back(ModuleState::BfresCacheEntry{
                        std::string(sheet), std::move(raw), ++st->map_cache_seq});
                    found = &st->map_bfres_cache.back();
                }
            }
            if (tex_name == "composite") {
                if (st->cached_comp_sheet != sheet || st->cached_comp_img.rgba.empty()) {
                    tok::tex::Image comp;
                    if (!CompositeRegionMap(*st, found->bytes, sheet, comp))
                        return EDEN_DSMOD_FALSE;
                    st->cached_comp_sheet = std::string(sheet);
                    st->cached_comp_img = std::move(comp);
                }
                const auto& full = st->cached_comp_img;
                if (!has_zoom || zoom_val <= 1.01) {
                    img = full;
                } else {
                    img.w = full.w;
                    img.h = full.h;
                    img.rgba.resize(static_cast<size_t>(img.w) * img.h * 4u);
                    const double inv_z = 1.0 / zoom_val;
                    for (u32 dy = 0; dy < img.h; ++dy) {
                        const double v = zoom_vy0 + (static_cast<double>(dy) + 0.5) * inv_z / static_cast<double>(img.h);
                        const double sy = std::clamp(v * static_cast<double>(full.h) - 0.5, 0.0, static_cast<double>(full.h - 1));
                        const u32 y0 = static_cast<u32>(sy);
                        const u32 y1 = std::min(y0 + 1u, full.h - 1u);
                        const double fy = sy - static_cast<double>(y0);
                        for (u32 dx = 0; dx < img.w; ++dx) {
                            const double u = zoom_vx0 + (static_cast<double>(dx) + 0.5) * inv_z / static_cast<double>(img.w);
                            const double sx = std::clamp(u * static_cast<double>(full.w) - 0.5, 0.0, static_cast<double>(full.w - 1));
                            const u32 x0 = static_cast<u32>(sx);
                            const u32 x1 = std::min(x0 + 1u, full.w - 1u);
                            const double fx = sx - static_cast<double>(x0);
                            const size_t i00 = (static_cast<size_t>(y0) * full.w + x0) * 4u;
                            const size_t i10 = (static_cast<size_t>(y0) * full.w + x1) * 4u;
                            const size_t i01 = (static_cast<size_t>(y1) * full.w + x0) * 4u;
                            const size_t i11 = (static_cast<size_t>(y1) * full.w + x1) * 4u;
                            const size_t di = (static_cast<size_t>(dy) * img.w + dx) * 4u;
                            for (int c = 0; c < 4; ++c) {
                                const double top = full.rgba[i00 + c] * (1.0 - fx) + full.rgba[i10 + c] * fx;
                                const double bot = full.rgba[i01 + c] * (1.0 - fx) + full.rgba[i11 + c] * fx;
                                img.rgba[di + c] = static_cast<u8>(std::clamp(top * (1.0 - fy) + bot * fy + 0.5, 0.0, 255.0));
                            }
                        }
                    }
                }
            } else if (!tok::tex::BfresBntxDecode(found->bytes, tex_name, img)) {
                if ((tex_name == "W6_2_Back" || tex_name == "W6_1_Back") &&
                    tok::tex::BfresBntxDecode(found->bytes, "W6_Back", img)) {
                    // Alias fallback for W6_Back
                } else {
                    return EDEN_DSMOD_FALSE;
                }
            }
            if (img.rgba.empty() || img.w == 0 || img.h == 0)
                return EDEN_DSMOD_FALSE;
        } else if (sv.size() > kCmnPrefix.size() &&
                   sv.substr(0, kCmnPrefix.size()) == kCmnPrefix) {
            const std::string_view tex_name = sv.substr(kCmnPrefix.size());
            std::lock_guard<std::mutex> lock(st->asset_mutex);
            if (tex_name == "Coin") {
                if (!st->cmn_coin_tried) {
                    st->cmn_coin_tried = true;
                    if (!ReadZstdRomfs(*host, "ui/cmn/Coin.bfres.zst", 2 * 1024 * 1024,
                                       8 * 1024 * 1024, st->cmn_coin_bfres)) {
                        ReadZstdRomfs(*host, "ui/cmn/Coin.bfres.zs", 2 * 1024 * 1024,
                                      8 * 1024 * 1024, st->cmn_coin_bfres);
                    }
                }
                if (st->cmn_coin_bfres.empty() ||
                    !tok::tex::BfresBntxDecode(st->cmn_coin_bfres, tex_name, img)) {
                    return EDEN_DSMOD_FALSE;
                }
            } else if (tex_name == "lg_UI_Cmn_HP_Hp") {
                if (!st->cmn_hp_tried) {
                    st->cmn_hp_tried = true;
                    if (!ReadZstdRomfs(*host, "ui/cmn/HP.bfres.zst", 2 * 1024 * 1024,
                                       8 * 1024 * 1024, st->cmn_hp_bfres)) {
                        ReadZstdRomfs(*host, "ui/cmn/HP.bfres.zs", 2 * 1024 * 1024,
                                      8 * 1024 * 1024, st->cmn_hp_bfres);
                    }
                }
                if (st->cmn_hp_bfres.empty() ||
                    !tok::tex::BfresBntxDecode(st->cmn_hp_bfres, tex_name, img)) {
                    return EDEN_DSMOD_FALSE;
                }
            } else {
                return EDEN_DSMOD_FALSE;
            }
            if (img.rgba.empty() || img.w == 0 || img.h == 0)
                return EDEN_DSMOD_FALSE;
        } else if (sv.size() > kTitlePrefix.size() &&
                   sv.substr(0, kTitlePrefix.size()) == kTitlePrefix) {
            const std::string_view tname = sv.substr(kTitlePrefix.size());
            if (tname != "logo")
                return EDEN_DSMOD_FALSE;
            std::lock_guard<std::mutex> lock(st->asset_mutex);
            if (!st->title_logo_tried) {
                st->title_logo_tried = true;
                ReadZstdRomfs(*host, "ui/title/TitleLogo.bfres.zst", 16 * 1024 * 1024,
                              64 * 1024 * 1024, st->title_logo_bfres);
            }
            if (st->title_logo_bfres.empty())
                return EDEN_DSMOD_FALSE;
            // TitleLogo.bfres.zst packs all 17 localized BNTX blocks (index 0 = JP, index 1 = US English)
            std::vector<size_t> bntx_offs;
            for (size_t i = 0; i + 0x40 <= st->title_logo_bfres.size(); i += 4) {
                if (std::memcmp(st->title_logo_bfres.data() + i, "BNTX", 4) == 0) {
                    bntx_offs.push_back(i);
                }
            }
            if (bntx_offs.empty())
                return EDEN_DSMOD_FALSE;
            const size_t pick = (bntx_offs.size() > 1) ? bntx_offs[1] : bntx_offs[0];
            std::vector<u8> sub(st->title_logo_bfres.begin() + pick, st->title_logo_bfres.end());
            if (!tok::tex::BntxDecode(sub, "lg_UI_TitleLogo", img) ||
                img.rgba.empty() || img.w == 0 || img.h == 0) {
                return EDEN_DSMOD_FALSE;
            }
        } else if (sv.size() > kUiPrefix.size() &&
                   sv.substr(0, kUiPrefix.size()) == kUiPrefix) {
            const std::string_view ui_name = sv.substr(kUiPrefix.size());
            if (ui_name != "pin_red" && ui_name != "pin_gold" && ui_name != "pin_muted")
                return EDEN_DSMOD_FALSE;
            const bool is_gold = (ui_name == "pin_gold");
            const bool is_muted = (ui_name == "pin_muted");
            constexpr int kSz = 48;
            img = tok::tex::Image(kSz, kSz);
            const float c = (kSz - 1) * 0.5f;
            const float r_fill = is_gold ? 15.5f : (is_muted ? 11.5f : 14.5f);
            const float r_white = is_gold ? 18.5f : (is_muted ? 14.0f : 18.0f);
            const float r_outer = is_gold ? 22.0f : (is_muted ? 17.5f : 21.5f);
            for (int y = 0; y < kSz; ++y) {
                for (int x = 0; x < kSz; ++x) {
                    const float dx = x - c;
                    const float dy = y - c;
                    const float dist = std::sqrt(dx * dx + dy * dy);
                    if (dist > r_outer + 0.8f)
                        continue;
                    u8 r = 0, g = 0, b = 0, a = 255;
                    if (dist <= r_fill) {
                        if (is_gold) {
                            const float t = std::clamp(dist / r_fill, 0.0f, 1.0f);
                            r = static_cast<u8>(252 - 7 * t);
                            g = static_cast<u8>(222 - 28 * t);
                            b = static_cast<u8>(110 - 44 * t);
                        } else if (is_muted) {
                            r = 110;
                            g = 101;
                            b = 91;
                        } else {
                            r = 229;
                            g = 57;
                            b = 53;
                        }
                    } else if (dist <= r_white) {
                        if (is_muted) {
                            r = 181;
                            g = 171;
                            b = 160;
                        } else {
                            r = 255;
                            g = 255;
                            b = 255;
                        }
                    } else {
                        r = 24;
                        g = 20;
                        b = 18;
                        if (dist > r_outer - 0.8f) {
                            const float cov = std::clamp((r_outer + 0.8f - dist) / 1.6f, 0.0f, 1.0f);
                            a = static_cast<u8>(std::lround(cov * 255.0f));
                        }
                    }
                    const size_t idx = (static_cast<size_t>(y) * kSz + x) * 4;
                    img.rgba[idx + 0] = r;
                    img.rgba[idx + 1] = g;
                    img.rgba[idx + 2] = b;
                    img.rgba[idx + 3] = a;
                }
            }
        } else {
            return EDEN_DSMOD_FALSE;
        }

        sink(receiver, img.w, img.h, img.rgba.data(), img.rgba.size());
        return EDEN_DSMOD_TRUE;
    } catch (...) {
        return EDEN_DSMOD_FALSE;
    }
}

const EdenDsmodModuleApi ModuleApi{
    EDEN_DSMOD_MODULE_ABI_VERSION,
    sizeof(EdenDsmodModuleApi),
    0,
    EDEN_DSMOD_MODULE_ABI_HASH,
    TitleId,
    "OrigamiKing DSMod",
    EDEN_DSMOD_CAP_ROMFS_READ | EDEN_DSMOD_CAP_EXTENSIONS | EDEN_DSMOD_CAP_WRITE_MEMORY,
    &SupportsBuild,
    &Create,
    &Destroy,
    &Sample,
    &Tick,
};

const EdenDsmodModuleExtensions ModuleExtensions{
    EDEN_DSMOD_EXT_VERSION,
    sizeof(EdenDsmodModuleExtensions),
    EDEN_DSMOD_EXT_HASH,
    &Configure,
    &OnAction,
    &LoadImage,
};

} // namespace

#ifdef _WIN32
#define DSMOD_EXPORT
#else
#define DSMOD_EXPORT __attribute__((visibility("default")))
#endif

extern "C" DSMOD_EXPORT const EdenDsmodModuleApi* eden_dsmod_get_module(std::uint32_t host_abi_version,
                                                                        std::uint64_t host_abi_hash) {
    return host_abi_version == EDEN_DSMOD_MODULE_ABI_VERSION &&
                   host_abi_hash == EDEN_DSMOD_MODULE_ABI_HASH
               ? &ModuleApi
               : nullptr;
}

extern "C" DSMOD_EXPORT const EdenDsmodModuleExtensions* eden_dsmod_get_extensions(
    std::uint32_t ext_version, std::uint64_t ext_hash) {
    return ext_version == EDEN_DSMOD_EXT_VERSION && ext_hash == EDEN_DSMOD_EXT_HASH
               ? &ModuleExtensions
               : nullptr;
}
