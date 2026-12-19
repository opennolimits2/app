#include "engine/nlvm/vm_native_method_run_function.hpp"

namespace engine::nlvm {
VMNativeMethodRunFunction* VMNativeMethodRunFunction::as_run_function() {
    return this;
}

VMNativeMethodRunFunction::~VMNativeMethodRunFunction() = default;
}
