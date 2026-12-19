#pragma once

#include "engine/intrusive_pointer.hpp"

#include <vector>

namespace nolimits {
struct EditObjectDrawObject;

std::vector<engine::IntrusivePointer<EditObjectDrawObject>>& unordered_object_registry();
std::vector<engine::IntrusivePointer<EditObjectDrawObject>>& ordered_object_registry();

void release_unordered_registered_object(EditObjectDrawObject* object);
void release_ordered_registered_object(EditObjectDrawObject* object);
}
