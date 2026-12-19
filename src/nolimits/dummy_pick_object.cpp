#include "nolimits/dummy_pick_object.hpp"

#include <cstdint>

namespace nolimits {
bool DummyPickObject::pick_available(std::uint64_t) const {
    return false;
}

void DummyPickObject::set_pick_selected(bool, std::uint64_t) {
}

bool DummyPickObject::pick_selected(std::uint64_t) const {
    return false;
}

std::uint64_t DummyPickObject::pick_count() const {
    return 0;
}

PickChangeFlags DummyPickObject::modification_flags() const {
    return {.flags = 0xffffffffu};
}

engine::IntrusivePointer<engine::RefObject> DummyPickObject::create_pick_memento(std::uint64_t, std::uint64_t) {
    return {};
}

bool DummyPickObject::restore_pick_memento(engine::RefObject*) {
    return false;
}

bool DummyPickObject::modify_pick(engine::RefObject*, PickMoveType, engine::Vector3<double> const*) {
    return false;
}

bool DummyPickObject::supports_move_type(PickMoveType, std::uint64_t) const {
    return false;
}

engine::Vector3<float> DummyPickObject::pick_position(std::uint64_t) const {
    return {.x = 0, .y = 0, .z = 0};
}
}
