#pragma once

#include "nolimits/support_handle.hpp"
#include "nolimits/supports.hpp"

#include "nolimits/pick_object_iterator.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct NLCoaster;

struct QuerySelectedSupportLocatorsPickObjectIterator : PickObjectIterator {
    NLCoaster* coaster = nullptr;
    std::vector<SupportHandle> locators;

    explicit QuerySelectedSupportLocatorsPickObjectIterator(NLCoaster* new_coaster);
    ~QuerySelectedSupportLocatorsPickObjectIterator() override;
    bool scene_objects_enabled() const override;
    bool numbering_enabled() const override;
    NLCoaster* restricted_coaster() const override;
    void visit(void* visited_object, std::int64_t at, std::uint64_t sub) override;
    std::size_t locator_count() const;
    SupportHandle const* locator_at(std::size_t index) const;
};
}
