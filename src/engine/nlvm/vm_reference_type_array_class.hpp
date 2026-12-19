#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/vm_array_class.hpp"
#include "engine/nlvm/vm_class.hpp"

#include <cstdint>

namespace engine::nlvm {
struct VMClass;
struct VMArrayClass;
struct VMReferenceTypeArrayClass;

struct VMReferenceTypeArrayClass : VMArrayClass {
    VMReferenceTypeArrayClass(VMClass const* object_base_class, VMClass const* component);
    VMReferenceTypeArrayClass* as_reference_type_array_class() override;
    std::uint32_t object_words(void const* object) const override;
    std::uint64_t reference_count(std::uint32_t const* object) const override;
    std::uint32_t reference_at(std::uint32_t const* object, std::uint64_t index) const override;
    static std::uint32_t reference_array_words(std::int32_t length);

    VMClass const* component_class = nullptr;
};
}
