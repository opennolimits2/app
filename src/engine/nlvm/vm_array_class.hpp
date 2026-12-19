#pragma once

#include "engine/nlvm/vm_class.hpp"

namespace engine::nlvm {
struct VMClass;
struct VMArrayClass;

struct VMArrayClass : VMClass {
    explicit VMArrayClass(VMClass const* object_base_class);
    VMArrayClass* as_array_class() override;

    bool primitive_element = false;
};
}
