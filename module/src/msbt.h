// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tok::msbt {

class Msbt {
public:
    bool Parse(const std::vector<uint8_t>& bytes);
    std::string Text(std::string_view label) const;
    bool Has(std::string_view label) const {
        return raw_.contains(std::string{label});
    }

    static std::string ToUtf8(std::u16string_view s);

private:
    std::unordered_map<std::string, std::u16string> raw_;
};

void AppendUtf8(std::string& out, char32_t cp);

} // namespace tok::msbt
