#include "engine/nlvm/virtual_machine.hpp"

namespace engine::nlvm {
NativeObjectEntryList::~NativeObjectEntryList() {
    for (auto& entry : entries) {
        entry.object.reset();
    }
}
}
