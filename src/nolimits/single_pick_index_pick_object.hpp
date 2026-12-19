#pragma once

#include "nolimits/pick_object.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {
struct SinglePickIndexPickObject : PickObject {
    bool pick_available(std::uint64_t index) const override;
    void set_pick_selected(bool selected, std::uint64_t index) override;
    bool pick_selected(std::uint64_t index) const override;
    std::uint64_t pick_count() const override;

    bool selected = false;
};
}
