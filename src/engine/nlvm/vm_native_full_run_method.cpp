#include "engine/nlvm/vm_native_full_run_method.hpp"

namespace engine::nlvm {
VMNativeFullRunMethod::VMNativeFullRunMethod() : stack_words(0x10) {}

VMNativeFullRunMethod* VMNativeFullRunMethod::as_full_run_method() {
    return this;
}
}
