#include "bflyt.h"

#include <algorithm>
#include <cstring>

namespace tok::lyt {
namespace {

uint16_t Le16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

int16_t LeS16(const uint8_t* p) {
    return static_cast<int16_t>(Le16(p));
}

uint32_t Le32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

uint64_t Le64(const uint8_t* p) {
    return static_cast<uint64_t>(Le32(p)) | (static_cast<uint64_t>(Le32(p + 4)) << 32);
}

float LeF32(const uint8_t* p) {
    uint32_t u = Le32(p);
    float f = 0.0f;
    std::memcpy(&f, &u, sizeof(f));
    return f;
}

std::string ReadBfresStr(const std::vector<uint8_t>& buf, uint64_t off) {
    if (off + 2 > buf.size())
        return {};
    const uint16_t len = Le16(buf.data() + off);
    if (off + 2 + len > buf.size())
        return {};
    return std::string(reinterpret_cast<const char*>(buf.data() + off + 2), len);
}

bool ParseFlyt(const std::vector<uint8_t>& buf, size_t base, MapLayout& out) {
    if (base + 0x14 > buf.size())
        return false;
    const uint16_t hdr_sz = Le16(buf.data() + base + 6);
    const uint16_t sec_cnt = Le16(buf.data() + base + 16);
    size_t cur = base + hdr_sz;

    std::vector<std::string> textures;
    std::vector<int> mat_tex_idx;

    struct Transform {
        float x{0.0f}, y{0.0f}, z{0.0f}, sx{1.0f}, sy{1.0f};
        bool visible{true};
    };
    std::vector<Transform> stack(1);

    for (uint16_t s = 0; s < sec_cnt && cur + 8 <= buf.size(); ++s) {
        const uint32_t ssz = Le32(buf.data() + cur + 4);
        if (ssz < 8 || cur + ssz > buf.size())
            break;
        const char* tag = reinterpret_cast<const char*>(buf.data() + cur);
        if (std::memcmp(tag, "txl1", 4) == 0 && ssz >= 12) {
            const uint16_t cnt = Le16(buf.data() + cur + 8);
            const size_t tbl = cur + 12;
            textures.reserve(cnt);
            for (uint16_t i = 0; i < cnt && tbl + (i + 1) * 4 <= cur + ssz; ++i) {
                const uint32_t rel = Le32(buf.data() + tbl + i * 4);
                const size_t str_p = tbl + rel;
                if (str_p < cur + ssz) {
                    const char* sp = reinterpret_cast<const char*>(buf.data() + str_p);
                    const size_t maxl = (cur + ssz) - str_p;
                    textures.emplace_back(sp, strnlen(sp, maxl));
                } else {
                    textures.emplace_back();
                }
            }
        } else if (std::memcmp(tag, "mat1", 4) == 0 && ssz >= 12) {
            const uint16_t cnt = Le16(buf.data() + cur + 8);
            const size_t tbl = cur + 12;
            mat_tex_idx.assign(cnt, -1);
            for (uint16_t i = 0; i < cnt && tbl + (i + 1) * 4 <= cur + ssz; ++i) {
                const uint32_t rel = Le32(buf.data() + tbl + i * 4);
                const size_t mp = cur + rel;
                if (mp + 0x3C <= cur + ssz) {
                    const uint32_t flags = Le32(buf.data() + mp + 0x34);
                    const uint32_t tex_cnt = flags & 3u;
                    if (tex_cnt > 0 && mp + 0x38 + 2 <= cur + ssz) {
                        mat_tex_idx[i] = Le16(buf.data() + mp + 0x38);
                    }
                }
            }
        } else if (std::memcmp(tag, "pas1", 4) == 0) {
            stack.push_back(stack.back());
        } else if (std::memcmp(tag, "pae1", 4) == 0) {
            if (stack.size() > 1)
                stack.pop_back();
        } else if ((std::memcmp(tag, "pan1", 4) == 0 || std::memcmp(tag, "pic1", 4) == 0) &&
                   ssz >= 0x54) {
            const uint8_t flags = buf[cur + 8];
            const bool vis = stack.back().visible && ((flags & 0x01u) != 0);
            char pname[25]{};
            std::memcpy(pname, buf.data() + cur + 0x0C, 24);
            const float tx = LeF32(buf.data() + cur + 0x2C);
            const float ty = LeF32(buf.data() + cur + 0x30);
            const float tz = LeF32(buf.data() + cur + 0x34);
            const float sx = LeF32(buf.data() + cur + 0x44);
            const float sy = LeF32(buf.data() + cur + 0x48);
            const float pw = LeF32(buf.data() + cur + 0x4C);
            const float ph = LeF32(buf.data() + cur + 0x50);

            Transform t = stack.back();
            t.x += tx * t.sx;
            t.y += ty * t.sy;
            t.z += tz;
            t.sx *= sx;
            t.sy *= sy;
            t.visible = vis;
            stack.back() = t;

            out.nodes.push_back(MapNode{pname, t.x, t.y});
            if (std::memcmp(tag, "pic1", 4) == 0 && vis && ssz >= 0x6A) {
                const uint16_t mat_idx = Le16(buf.data() + cur + 0x68);
                if (mat_idx < mat_tex_idx.size()) {
                    const int tidx = mat_tex_idx[mat_idx];
                    if (tidx >= 0 && static_cast<size_t>(tidx) < textures.size()) {
                        out.sprites.push_back(MapSprite{
                            pname, textures[tidx], t.x, t.y, t.z, t.sx, t.sy, pw, ph});
                    }
                }
            }
        }
        cur += ssz;
    }
    return !out.sprites.empty();
}

bool ParseBfresFmdl(const std::vector<uint8_t>& buf, size_t fmdl_off, MapLayout& out) {
    if (fmdl_off + 0x70 > buf.size())
        return false;
    const uint64_t fskl_off = Le64(buf.data() + fmdl_off + 0x18);
    const uint64_t fshp_arr = Le64(buf.data() + fmdl_off + 0x28);
    const uint16_t fshp_cnt = Le16(buf.data() + fmdl_off + 0x6A);
    if (fskl_off + 0x40 > buf.size() || std::memcmp(buf.data() + fskl_off, "FSKL", 4) != 0)
        return false;

    const uint64_t bone_arr = Le64(buf.data() + fskl_off + 0x10);
    const uint16_t bone_cnt = Le16(buf.data() + fskl_off + 0x38);
    constexpr size_t kBoneStride = 0x60;
    if (bone_arr + static_cast<size_t>(bone_cnt) * kBoneStride > buf.size())
        return false;

    struct BoneLocal {
        std::string name;
        int16_t parent{-1};
        float sx{1.0f}, sy{1.0f};
        float tx{0.0f}, ty{0.0f}, tz{0.0f};
    };
    std::vector<BoneLocal> bones(bone_cnt);
    for (uint16_t i = 0; i < bone_cnt; ++i) {
        const uint8_t* b = buf.data() + bone_arr + i * kBoneStride;
        bones[i].name = ReadBfresStr(buf, Le64(b + 0x00));
        bones[i].parent = LeS16(b + 0x2A);
        bones[i].sx = LeF32(b + 0x38);
        bones[i].sy = LeF32(b + 0x3C);
        bones[i].tx = LeF32(b + 0x54);
        bones[i].ty = LeF32(b + 0x58);
        bones[i].tz = LeF32(b + 0x5C);
    }

    auto world_of = [&](int idx, float& wx, float& wy, float& wz, float& wsx, float& wsy) {
        int chain[32]{};
        int depth = 0;
        int cur = idx;
        while (cur >= 0 && cur < static_cast<int>(bone_cnt) && depth < 32) {
            chain[depth++] = cur;
            cur = bones[cur].parent;
        }
        wx = 0.0f;
        wy = 0.0f;
        wz = 0.0f;
        wsx = 1.0f;
        wsy = 1.0f;
        for (int d = depth - 1; d >= 0; --d) {
            const auto& bn = bones[chain[d]];
            wx += bn.tx * wsx;
            wy += bn.ty * wsy;
            wz += bn.tz;
            wsx *= bn.sx;
            wsy *= bn.sy;
        }
    };

    out.nodes.reserve(bone_cnt);
    for (uint16_t i = 0; i < bone_cnt; ++i) {
        float wx = 0, wy = 0, wz = 0, wsx = 1, wsy = 1;
        world_of(i, wx, wy, wz, wsx, wsy);
        out.nodes.push_back(MapNode{bones[i].name, wx, wy});
    }

    constexpr size_t kShapeStride = 0x60;
    if (fshp_arr + static_cast<size_t>(fshp_cnt) * kShapeStride > buf.size())
        return false;

    out.sprites.reserve(fshp_cnt);
    for (uint16_t s = 0; s < fshp_cnt; ++s) {
        const uint8_t* sh = buf.data() + fshp_arr + s * kShapeStride;
        if (std::memcmp(sh, "FSHP", 4) != 0)
            continue;
        const std::string sh_name = ReadBfresStr(buf, Le64(sh + 0x08));
        const uint16_t raw_bone_idx = Le16(sh + 0x52);
        const size_t mt_pos = sh_name.find("__Mt_");
        if (mt_pos == std::string::npos)
            continue;
        const std::string bone_name = sh_name.substr(0, mt_pos);
        const std::string tex_name = sh_name.substr(mt_pos + 5);
        int bone_idx = -1;
        for (uint16_t b = 0; b < bone_cnt; ++b) {
            if (bones[b].name == bone_name) {
                bone_idx = static_cast<int>(b);
                break;
            }
        }
        if (bone_idx < 0 && raw_bone_idx < bone_cnt)
            bone_idx = static_cast<int>(raw_bone_idx);
        if (bone_idx < 0)
            continue;
        float wx = 0, wy = 0, wz = 0, wsx = 1, wsy = 1;
        world_of(bone_idx, wx, wy, wz, wsx, wsy);
        out.sprites.push_back(MapSprite{bone_name, tex_name, wx, wy, wz, wsx, wsy, 0.0f, 0.0f});
    }

    std::stable_sort(out.sprites.begin(), out.sprites.end(),
                     [](const MapSprite& a, const MapSprite& b) { return a.wz < b.wz; });
    return !out.sprites.empty();
}

} // namespace

bool ParseMapLayout(const std::vector<uint8_t>& buf, MapLayout& out) {
    out.sprites.clear();
    out.nodes.clear();
    for (size_t i = 0; i + 0x20 <= buf.size(); i += 4) {
        if (std::memcmp(buf.data() + i, "FLYT", 4) == 0)
            return ParseFlyt(buf, i, out);
    }
    for (size_t i = 0; i + 0x70 <= buf.size(); i += 4) {
        if (std::memcmp(buf.data() + i, "FMDL", 4) == 0)
            return ParseBfresFmdl(buf, i, out);
    }
    return false;
}

} // namespace tok::lyt
