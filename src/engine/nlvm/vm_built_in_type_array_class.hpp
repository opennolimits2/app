#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/vm_array_class.hpp"
#include "engine/nlvm/vm_class.hpp"

#include <cstdint>

namespace engine::nlvm {
struct VMClass;
struct VMArrayClass;
struct VMBuiltInTypeArrayClass;

struct VMBuiltInTypeArrayClass : VMArrayClass {
    VMBuiltInTypeArrayClass(PrimitiveArrayElementType type, VMClass const* object_base_class);
    VMBuiltInTypeArrayClass* as_built_in_type_array_class() override;
    std::uint32_t object_words(void const* object) const override;
    std::uint64_t reference_count(std::uint32_t const* object) const override;
    std::uint32_t reference_at(std::uint32_t const* object, std::uint64_t index) const override;
    std::uint32_t array_words(std::int32_t length) const;

    PrimitiveArrayElementType element_type = PrimitiveArrayElementType::boolean_value;
};
}
