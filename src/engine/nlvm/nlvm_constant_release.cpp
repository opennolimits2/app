#include "engine/nlvm/class_name_constant.hpp"

#include "engine/benaphore_guard.hpp"
#include "engine/nlvm/double_constant.hpp"
#include "engine/nlvm/float_constant.hpp"
#include "engine/nlvm/instance_field_reference_constant.hpp"
#include "engine/nlvm/integer_constant.hpp"
#include "engine/nlvm/interface_method_reference_constant.hpp"
#include "engine/nlvm/long_constant.hpp"
#include "engine/nlvm/method_reference_constant.hpp"
#include "engine/nlvm/name_and_type_constant.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/static_field_reference_constant.hpp"
#include "engine/nlvm/static_method_reference_constant.hpp"
#include "engine/nlvm/string_constant.hpp"
#include "engine/nlvm/utf8_constant.hpp"

#include <bit>
#include <cstdint>

namespace engine::nlvm {

template <typename Cache, typename Key>
void ConstantInfo::erase_expired(Cache& cache, Benaphore& lock, Key const& key) {
    BenaphoreGuard const guard(lock);
    auto const found = cache.find(key);
    if (found == cache.end() || !found->second.expired()) {
        return;
    }
    cache.erase(found);
}

Utf8Constant::~Utf8Constant() {
    erase_expired(utf8_constant_cache(), utf8_constant_lock(), text);
}

IntegerConstant::~IntegerConstant() {
    erase_expired(integer_constant_cache(), integer_constant_lock(), value);
}

LongConstant::~LongConstant() {
    erase_expired(long_constant_cache(), long_constant_lock(), value);
}

FloatConstant::~FloatConstant() {
    erase_expired(float_constant_cache(), float_constant_lock(), std::bit_cast<std::uint32_t>(value));
}

DoubleConstant::~DoubleConstant() {
    erase_expired(double_constant_cache(), double_constant_lock(), std::bit_cast<std::uint64_t>(value));
}

StringConstant::~StringConstant() {
    erase_expired(string_constant_cache(), string_constant_lock(), utf8_index);
}

MethodReferenceConstant::~MethodReferenceConstant() {
    auto const key = static_cast<std::uint64_t>(class_index) | (static_cast<std::uint64_t>(name_and_type_index) << 16) |
                     (special_call ? std::uint64_t{1} << 32 : 0) | (virtual_call ? std::uint64_t{1} << 48 : 0);
    erase_expired(method_reference_constant_cache(), method_reference_constant_lock(), key);
}

StaticMethodReferenceConstant::~StaticMethodReferenceConstant() {
    erase_expired(static_method_reference_constant_cache(), static_method_reference_constant_lock(),
                  field_reference_key(class_index, name_and_type_index));
}

InterfaceMethodReferenceConstant::~InterfaceMethodReferenceConstant() {
    erase_expired(interface_method_reference_constant_cache(), interface_method_reference_constant_lock(),
                  field_reference_key(class_index, name_and_type_index));
}

StaticFieldReferenceConstant::~StaticFieldReferenceConstant() {
    erase_expired(static_field_reference_constant_cache(), static_field_reference_constant_lock(),
                  field_reference_key(class_index, name_and_type_index));
}

InstanceFieldReferenceConstant::~InstanceFieldReferenceConstant() {
    erase_expired(instance_field_reference_constant_cache(), instance_field_reference_constant_lock(),
                  field_reference_key(class_index, name_and_type_index));
}

ClassNameConstant::~ClassNameConstant() {
    erase_expired(class_constant_cache(), class_constant_lock(), name_index);
}

NameAndTypeConstant::~NameAndTypeConstant() {
    erase_expired(name_and_type_constant_cache(), name_and_type_constant_lock(), field_reference_key(name_index, descriptor_index));
}

}
