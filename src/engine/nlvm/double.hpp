#pragma once

#include "engine/nlvm/vm_state.hpp"

namespace engine::nlvm::native::nlvm_::lang {
struct Double : NativeMethodObject {
    Double();
    void resolve_fields(VirtualMachine* machine) override;

    NativeField value;
};
}
