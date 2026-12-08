// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/mods/dsmod_module_extensions.h"

namespace tok::tex {

struct Image {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> rgba;

    Image() = default;
    Image(int width, int height)
        : w{width > 0 ? width : 0},
          h{height > 0 ? height : 0},
          rgba(static_cast<size_t>(w) * static_cast<size_t>(h) * 4, 0) {}

    bool Empty() const {
        return w <= 0 || h <= 0 || rgba.size() < static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
    }
};

void SetAstcDecoder(void* userdata, EdenDsmodAstcDecoder decode);

bool BntxDecodeAny(const uint8_t* bytes, size_t size, std::string_view tex, Image& out);
bool BntxDecode(const std::vector<uint8_t>& bntx, std::string_view tex, Image& out);
bool BfresBntxDecode(const std::vector<uint8_t>& bfres, std::string_view tex, Image& out);
std::vector<std::string> BfresBntxList(const std::vector<uint8_t>& bfres);

} // namespace tok::tex
