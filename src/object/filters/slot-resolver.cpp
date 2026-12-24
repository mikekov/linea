// SPDX-License-Identifier: GPL-2.0-or-later
#include "slot-resolver.h"

#include <cstring>
#include <optional>

#include "display/nr-filter-types.h"

static auto read_special_name(const std::string& name) -> std::optional<int> {
    static const auto dict =
        std::unordered_map<std::string, int>{{"SourceGraphic", Linea::Filters::NR_FILTER_SOURCEGRAPHIC},
                                             {"SourceAlpha", Linea::Filters::NR_FILTER_SOURCEALPHA},
                                             {"StrokePaint", Linea::Filters::NR_FILTER_STROKEPAINT},
                                             {"FillPaint", Linea::Filters::NR_FILTER_FILLPAINT},
                                             {"BackgroundImage", Linea::Filters::NR_FILTER_BACKGROUNDIMAGE},
                                             {"BackgroundAlpha", Linea::Filters::NR_FILTER_BACKGROUNDALPHA}};

    if (auto it = dict.find(name); it != dict.end()) {
        return it->second;
    }

    return {};
}

int SlotResolver::read(const std::optional<std::string>& name) const {
    return name ? read(*name) : Linea::Filters::NR_FILTER_SLOT_NOT_SET;
}

int SlotResolver::read(const std::string& name) const {
    if (auto ret = read_special_name(name)) {
        return *ret;
    }

    if (auto it = map.find(name); it != map.end()) {
        return it->second;
    }

    return Linea::Filters::NR_FILTER_SLOT_NOT_SET;
}

int SlotResolver::write(const std::optional<std::string>& name) {
    return name ? write(*name) : Linea::Filters::NR_FILTER_SLOT_NOT_SET;
}

int SlotResolver::write(const std::string& name) {
    auto [it, ret] = map.try_emplace(name);

    if (ret) {
        it->second = next;
        next++;
    }

    return it->second;
}
