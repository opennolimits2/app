#pragma once

#include <cstdint>
#include <map>

namespace nolimits {
struct PrefabSupportComponent {
    virtual void set_prefab_index(std::int32_t index);
    virtual void clear_prefab_index();
    virtual ~PrefabSupportComponent();

    std::int32_t prefab_index = -1;
};
}
