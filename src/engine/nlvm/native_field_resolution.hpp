#pragma once

#include "engine/nlvm/method_reference.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/nlvm_native.hpp"
#include "engine/nlvm/nlvm_native_math3d.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/ref_object.hpp"

#include <memory>
#include <new>

namespace engine::nlvm {

MethodReference& constructor_method();

}

