#include "engine/nlvm/float.hpp"

#include "engine/nlvm/native_registry.hpp"

namespace engine::nlvm {
namespace {
using native::nlvm_::lang::Float;
}

namespace native::nlvm_::lang {
Float::Float() {
    value.initialize();
}
}
}
