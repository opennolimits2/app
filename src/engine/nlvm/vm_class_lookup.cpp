#include "engine/nlvm/vm_state.hpp"

#include "engine/nlvm/class_name.hpp"
#include "engine/nlvm/field_reference.hpp"
#include "engine/nlvm/nlvm_references.hpp"
#include "engine/nlvm/vm_built_in_type_array_class.hpp"
#include "engine/nlvm/vm_reference_type_array_class.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>

namespace engine::nlvm {

ClassName& object_class_name() {
    static ClassName name(ClassNameText{.text = "nlvm/lang/Object", .length = 16});
    return name;
}

ClassName& string_class_name() {
    static ClassName name(ClassNameText{.text = "nlvm/lang/String", .length = 16});
    return name;
}

ObjectFieldReference& string_value_field() {
    static ObjectFieldReference field("m_aValue", "[C");
    return field;
}

VMClass* VirtualMachine::primitive_array_class(VMState* state, PrimitiveArrayElementType type) {
    auto& slot = primitive_array_classes[static_cast<std::size_t>(type)];
    if (slot != nullptr) {
        return slot.get();
    }
    auto* const object_base_class = find_class(state, &object_class_name(), 1);
    slot = std::make_unique<VMBuiltInTypeArrayClass>(type, object_base_class);
    return slot.get();
}

VMClass* VirtualMachine::find_array_class(VMState* state, VMClass* component_class, std::int32_t dimensions) {
    if (auto const found = array_classes.find(component_class); found != array_classes.end()) {
        return found->second.get();
    }
    auto* const object_base_class = find_class(state, &object_class_name(), dimensions);
    if (object_base_class == nullptr) {
        return nullptr;
    }
    return array_classes.emplace(component_class, std::make_unique<VMReferenceTypeArrayClass>(object_base_class, component_class)).first->second.get();
}

void VirtualMachine::resolve_string_class() {
    if (string_class != nullptr) {
        return;
    }
    auto* const vm_class = find_class(nullptr, &string_class_name(), 1);
    auto const* const field = vm_class->find_field(nullptr, &string_value_field(), 1);
    string_class = vm_class;
    string_characters_field = field;
    string_characters_word = field->word;
}
}
