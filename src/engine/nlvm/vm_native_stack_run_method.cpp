#include "engine/nlvm/vm_native_stack_run_method.hpp"

namespace engine::nlvm {
VMNativeStackRunMethod* VMNativeStackRunMethod::as_stack_run_method() {
    return this;
}
}
