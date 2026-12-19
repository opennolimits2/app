#include "engine/unique_id_allocator.hpp"

namespace engine {
UniqueIdAllocator& UniqueIdAllocator::instance() {
    static UniqueIdAllocator allocator;
    return allocator;
}
}
