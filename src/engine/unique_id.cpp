#include "engine/unique_id.hpp"

#include "engine/allege.hpp"
#include "engine/unique_id_allocator.hpp"

#include <cstddef>
#include <cstdint>
#include <mutex>

namespace engine {
constexpr std::size_t UNIQUE_ID_LIMIT = 0xfffffffe;

constexpr char TOO_MANY_UNIQUE_IDS[] = "Too many Unique Ids";

UniqueId::UniqueId() {
    auto& allocator = UniqueIdAllocator::instance();
    std::lock_guard const guard(allocator.lock);
    auto& used_ids = allocator.used_ids;
    auto const size = used_ids.size();
    if (size != 0) {
        if (size == UNIQUE_ID_LIMIT) {
            Tools::intern_error(TOO_MANY_UNIQUE_IDS);
        }
        for (std::size_t index = 0; index != size; ++index) {
            if (!used_ids[index]) {
                used_ids[index] = true;
                value = static_cast<std::int32_t>(index + 1);
                return;
            }
        }
    }
    value = static_cast<std::int32_t>(size + 1);
    used_ids.push_back(true);
}

UniqueId::~UniqueId() {
    if (value == 0) {
        return;
    }
    auto& allocator = UniqueIdAllocator::instance();
    std::lock_guard const guard(allocator.lock);
    allocator.used_ids[static_cast<std::uint32_t>(value - 1)] = false;
}
}
