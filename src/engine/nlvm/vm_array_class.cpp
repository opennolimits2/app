#include "engine/nlvm/vm_array_class.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <string>

namespace engine::nlvm {
VMArrayClass* VMArrayClass::as_array_class() {
    return this;
}

VMArrayClass::VMArrayClass(VMClass const* object_base_class) : VMClass(false, 0, true, std::string()) {
    ASSERT(object_base_class->finished_loading);
    ASSERT(object_base_class->instance_word_count == 2);
    superclass = object_base_class;
    if (object_base_class != this) {
        virtual_methods = object_base_class->virtual_methods;
    }
}
}
