#include "engine/smoothing_group_normal.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/model.hpp"
#include "engine/scalar_math.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
void SmoothingGroupNormal::add(std::vector<SmoothingGroupNormal>& entries, std::uint32_t groups, Vector3<float> const& normal) {
    auto added = false;
    auto merged = false;
    for (auto& entry : entries) {
        if ((entry.groups & groups) == 0) {
            continue;
        }
        if (entry.groups != groups) {
            entry.groups = entry.groups | groups;
            merged = true;
        }
        if (!added) {
            entry.normal.x = normal.x + entry.normal.x;
            entry.normal.y = normal.y + entry.normal.y;
            entry.normal.z = normal.z + entry.normal.z;
        }
        added = true;
    }
    if (!added) {
        entries.push_back({.groups = groups, .normal = normal});
    }
    if (!merged || entries.size() <= 1) {
        return;
    }
    for (auto outer = entries.size() - 1; outer != 0; --outer) {
        for (auto inner = entries.size() - 1; inner > outer - 1; --inner) {
            auto& kept = entries[outer - 1];
            auto const& removed = entries[inner];
            if ((removed.groups & kept.groups) == 0) {
                continue;
            }
            kept.groups = removed.groups | kept.groups;
            kept.normal.x = removed.normal.x + kept.normal.x;
            kept.normal.y = removed.normal.y + kept.normal.y;
            kept.normal.z = removed.normal.z + kept.normal.z;
            entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(inner));
        }
    }
}
}
