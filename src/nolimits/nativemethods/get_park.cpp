#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/nlvm/native_object_initialization.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"

#include <utility>

namespace nolimits::nativemethods::com::nolimitscoaster {
void Editor_::GetPark::run(VMState* state) {
    auto const* const editor = editor_instance.get();
    if (editor == nullptr || editor->park == nullptr) {
        state->native_return_null();
        return;
    }
    auto const self = state->native_get_this_reference();
    auto result = state->native_get_reference_field(self, &park);
    if (result.handle == 0) {
        auto created = state->native_create_instance(&park_class_name());
        std::swap(result.handle, created.handle);
        std::swap(result.virtual_machine, created.virtual_machine);
        state->native_set_reference_field(self.handle, &park, result.handle);
    }
    state->native_return_reference(result);
}
}

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

nativemethods::com::nolimitscoaster::Editor_::GetPark::GetPark() {
    park.initialize();
}
}
