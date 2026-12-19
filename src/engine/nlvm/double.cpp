#include "engine/nlvm/double.hpp"

#include "engine/nlvm/native_registry.hpp"

namespace engine::nlvm {
namespace {
using native::nlvm_::lang::Double;
}

namespace native::nlvm_::lang {
Double::Double() {
    value.initialize();
}
}
}
