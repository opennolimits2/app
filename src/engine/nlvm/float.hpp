#pragma once

#include "engine/nlvm/vm_state.hpp"

namespace engine::nlvm::native::nlvm_::lang {
struct Float : NativeMethodObject {
    Float();
    void resolve_fields(VirtualMachine* machine) override;

    NativeField value;
};
}
