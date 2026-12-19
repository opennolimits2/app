#pragma once

#include "engine/benaphore.hpp"
#include "engine/file_path.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/method_info.hpp"
#include "engine/ref_object.hpp"
#include "engine/string_w.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace engine::nlvm {
struct VMClass;
enum class Opcode : std::uint8_t;

enum class ConstantPoolTag : std::uint8_t {
    utf8 = 1,
    integer = 3,
    float_32 = 4,
    long_64 = 5,
    double_64 = 6,
    class_reference = 7,
    string = 8,
    instance_field = 9,
    method = 10,
    interface_method = 11,
    name_and_type = 12,
    static_method = 13,
    static_field = 14,
};

struct ConstantInfo {
    virtual ~ConstantInfo() = default;

    ConstantPoolTag tag{};

    bool utf8_equals(char const* text) const;
    template <typename Info>
    Info const* as() const {
        return static_cast<Info const*>(this);
    }

protected:
    template <typename Cache, typename Key>
    static void erase_expired(Cache& cache, Benaphore& lock, Key const& key);
    static std::uint32_t field_reference_key(std::uint16_t class_index, std::uint16_t name_and_type_index);
};

using ConstantCache = std::map<std::uint16_t, std::weak_ptr<ConstantInfo>>;
using Utf8ConstantCache = std::map<std::string, std::weak_ptr<ConstantInfo>>;
using NameAndTypeConstantCache = std::map<std::uint32_t, std::weak_ptr<ConstantInfo>>;
using IntegerConstantCache = std::map<std::int32_t, std::weak_ptr<ConstantInfo>>;
using LongConstantCache = std::map<std::int64_t, std::weak_ptr<ConstantInfo>>;
using FloatConstantCache = std::map<std::uint32_t, std::weak_ptr<ConstantInfo>>;
using DoubleConstantCache = std::map<std::uint64_t, std::weak_ptr<ConstantInfo>>;
using MethodReferenceConstantCache = std::map<std::uint64_t, std::weak_ptr<ConstantInfo>>;

NameAndTypeConstantCache& static_field_reference_constant_cache();
Benaphore& static_field_reference_constant_lock();
NameAndTypeConstantCache& instance_field_reference_constant_cache();
Benaphore& instance_field_reference_constant_lock();
NameAndTypeConstantCache& static_method_reference_constant_cache();
Benaphore& static_method_reference_constant_lock();
NameAndTypeConstantCache& interface_method_reference_constant_cache();
Benaphore& interface_method_reference_constant_lock();
IntegerConstantCache& integer_constant_cache();
Benaphore& integer_constant_lock();
LongConstantCache& long_constant_cache();
Benaphore& long_constant_lock();
FloatConstantCache& float_constant_cache();
Benaphore& float_constant_lock();
DoubleConstantCache& double_constant_cache();
Benaphore& double_constant_lock();
Utf8ConstantCache& utf8_constant_cache();
Benaphore& utf8_constant_lock();
ConstantCache& class_constant_cache();
Benaphore& class_constant_lock();
ConstantCache& string_constant_cache();
Benaphore& string_constant_lock();
NameAndTypeConstantCache& name_and_type_constant_cache();
Benaphore& name_and_type_constant_lock();
MethodReferenceConstantCache& method_reference_constant_cache();
Benaphore& method_reference_constant_lock();

std::shared_ptr<ConstantInfo> intern_utf8_string_constant(std::string const& text);
std::shared_ptr<ConstantInfo> intern_string_constant(std::uint16_t utf8_index);

}
