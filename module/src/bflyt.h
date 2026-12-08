#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace tok::lyt {

struct MapSprite {
    std::string bone_name;
    std::string tex_name;
    float wx{0.0f};
    float wy{0.0f};
    float wz{0.0f};
    float sx{1.0f};
    float sy{1.0f};
    float w{0.0f}; // non-zero when explicitly specified by FLYT
    float h{0.0f};
};

struct MapNode {
    std::string name;
    float wx{0.0f};
    float wy{0.0f};
};

struct MapLayout {
    std::vector<MapSprite> sprites;
    std::vector<MapNode> nodes;
};

// Parses either an embedded FLYT layout or Switch BFRES FMDL/FSKL/FSHP hierarchy
// from a decompressed SheetMap_*.bfres buffer.
bool ParseMapLayout(const std::vector<uint8_t>& buf, MapLayout& out);

} // namespace tok::lyt
