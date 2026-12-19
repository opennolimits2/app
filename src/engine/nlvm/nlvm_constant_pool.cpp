#include "engine/nlvm/class_name_constant.hpp"

#include "engine/benaphore.hpp"
#include "engine/benaphore_guard.hpp"
#include "engine/nlvm/constant_pool.hpp"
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
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace engine::nlvm {

template <typename Info, typename Cache, typename Key, typename Initialize>
std::shared_ptr<ConstantInfo> ConstantPool::intern(Cache& cache, Benaphore& lock, Key const& key, Initialize initialize) {
    BenaphoreGuard const guard(lock);
    auto& slot = cache[key];
    if (auto existing = slot.lock()) {
        return existing;
    }
    auto created = std::make_shared<Info>();
    initialize(*created);
    std::shared_ptr<ConstantInfo> shared = created;
    slot = shared;
    return shared;
}

template <typename Matches, typename Create>
std::uint16_t ConstantPool::find_or_add(Matches matches, Create create) {
    auto const entry_count = entries.size();
    if (entry_count >= 2) {
        auto const count = std::max<std::size_t>(entry_count, 2);
        for (std::size_t index = 1; index != count; ++index) {
            if (auto const result = matches(entries[index], index)) {
                return *result;
            }
        }
        if (entry_count == MAX_ENTRIES) {
            return 0;
        }
    }
    auto const interned = create();
    entries.push_back(interned);
    return static_cast<std::uint16_t>(entry_count);
}

template <typename Create>
std::uint16_t ConstantPool::find_or_add_utf8_text(std::string_view text, Create create) {
    return find_or_add(
        [&](std::shared_ptr<ConstantInfo> const& entry, std::size_t index) -> std::optional<std::uint16_t> {
            if (entry->tag != ConstantPoolTag::utf8) {
                return std::nullopt;
            }
            auto const& candidate = entry->as<Utf8Constant>()->text;
            if (candidate.size() != text.size() || std::string_view(candidate) != text) {
                return std::nullopt;
            }
            return static_cast<std::uint16_t>(index);
        },
        create);
}

template <typename Info, ConstantPoolTag tag>
std::uint16_t ConstantPool::find_or_add_field_reference(std::uint16_t class_index, std::uint16_t name_and_type_index, NameAndTypeConstantCache& cache,
                                                        Benaphore& lock) {
    return find_or_add(
        [&](std::shared_ptr<ConstantInfo> const& entry, std::size_t index) -> std::optional<std::uint16_t> {
            if (entry->tag != tag) {
                return std::nullopt;
            }
            auto const* candidate = entry->as<Info>();
            if (candidate->class_index != class_index || candidate->name_and_type_index != name_and_type_index) {
                return std::nullopt;
            }
            return static_cast<std::uint16_t>(index);
        },
        [&] {
            auto const key = static_cast<std::uint32_t>(class_index) | (static_cast<std::uint32_t>(name_and_type_index) << 16);
            return intern<Info>(cache, lock, key, [&](Info& created) {
                created.tag = tag;
                created.class_index = class_index;
                created.name_and_type_index = name_and_type_index;
            });
        });
}

std::uint16_t ConstantPool::find_or_add_method_reference(std::uint16_t class_index, std::uint16_t name_and_type_index, bool for_special_call) {
    auto const entry_count = entries.size();
    auto append = [&](bool special_call, bool virtual_call) {
        auto const key = static_cast<std::uint64_t>(class_index) | (static_cast<std::uint64_t>(name_and_type_index) << 16) |
                         (special_call ? std::uint64_t{1} << 32 : 0) | (virtual_call ? std::uint64_t{1} << 48 : 0);
        auto const interned = intern<MethodReferenceConstant>(method_reference_constant_cache(), method_reference_constant_lock(), key,
                                                              [&](MethodReferenceConstant& created) {
                                                                  created.tag = ConstantPoolTag::method;
                                                                  created.class_index = class_index;
                                                                  created.name_and_type_index = name_and_type_index;
                                                                  created.special_call = special_call;
                                                                  created.virtual_call = virtual_call;
                                                              });
        entries.push_back(interned);
        return static_cast<std::uint16_t>(entry_count);
    };
    if (entry_count >= 2) {
        auto const count = std::max<std::size_t>(entries.size(), 2);
        for (std::size_t index = 1; index != count; ++index) {
            auto const& entry = entries[index];
            if (entry->tag != ConstantPoolTag::method) {
                continue;
            }
            auto const* candidate = entry->as<MethodReferenceConstant>();
            if (candidate->class_index != class_index || candidate->name_and_type_index != name_and_type_index) {
                continue;
            }
            if (for_special_call) {
                if (candidate->special_call) {
                    return static_cast<std::uint16_t>(index);
                }
                return append(true, candidate->virtual_call);
            }
            if (candidate->virtual_call) {
                return static_cast<std::uint16_t>(index);
            }
            return append(candidate->special_call, true);
        }
        if (entry_count == MAX_ENTRIES) {
            return 0;
        }
    }
    return append(for_special_call, !for_special_call);
}

NameAndTypeConstantCache& static_field_reference_constant_cache() {
    static NameAndTypeConstantCache cache;
    return cache;
}

Benaphore& static_field_reference_constant_lock() {
    static Benaphore lock;
    return lock;
}

NameAndTypeConstantCache& instance_field_reference_constant_cache() {
    static NameAndTypeConstantCache cache;
    return cache;
}

Benaphore& instance_field_reference_constant_lock() {
    static Benaphore lock;
    return lock;
}

NameAndTypeConstantCache& static_method_reference_constant_cache() {
    static NameAndTypeConstantCache cache;
    return cache;
}

Benaphore& static_method_reference_constant_lock() {
    static Benaphore lock;
    return lock;
}

NameAndTypeConstantCache& interface_method_reference_constant_cache() {
    static NameAndTypeConstantCache cache;
    return cache;
}

Benaphore& interface_method_reference_constant_lock() {
    static Benaphore lock;
    return lock;
}

IntegerConstantCache& integer_constant_cache() {
    static IntegerConstantCache cache;
    return cache;
}

Benaphore& integer_constant_lock() {
    static Benaphore lock;
    return lock;
}

LongConstantCache& long_constant_cache() {
    static LongConstantCache cache;
    return cache;
}

Benaphore& long_constant_lock() {
    static Benaphore lock;
    return lock;
}

FloatConstantCache& float_constant_cache() {
    static FloatConstantCache cache;
    return cache;
}

Benaphore& float_constant_lock() {
    static Benaphore lock;
    return lock;
}

DoubleConstantCache& double_constant_cache() {
    static DoubleConstantCache cache;
    return cache;
}

Benaphore& double_constant_lock() {
    static Benaphore lock;
    return lock;
}

Utf8ConstantCache& utf8_constant_cache() {
    static Utf8ConstantCache cache;
    return cache;
}

Benaphore& utf8_constant_lock() {
    static Benaphore lock;
    return lock;
}

ConstantCache& class_constant_cache() {
    static ConstantCache cache;
    return cache;
}

Benaphore& class_constant_lock() {
    static Benaphore lock;
    return lock;
}

ConstantCache& string_constant_cache() {
    static ConstantCache cache;
    return cache;
}

Benaphore& string_constant_lock() {
    static Benaphore lock;
    return lock;
}

NameAndTypeConstantCache& name_and_type_constant_cache() {
    static NameAndTypeConstantCache cache;
    return cache;
}

Benaphore& name_and_type_constant_lock() {
    static Benaphore lock;
    return lock;
}

MethodReferenceConstantCache& method_reference_constant_cache() {
    static MethodReferenceConstantCache cache;
    return cache;
}

Benaphore& method_reference_constant_lock() {
    static Benaphore lock;
    return lock;
}

std::shared_ptr<ConstantInfo> intern_utf8_string_constant(std::string const& text) {
    return ConstantPool::intern<Utf8Constant>(utf8_constant_cache(), utf8_constant_lock(), text, [&](Utf8Constant& created) {
        created.tag = ConstantPoolTag::utf8;
        created.text = text;
        StringW converted(created.text);
        created.wide_text.assign_moved(converted);
    });
}

std::shared_ptr<ConstantInfo> intern_string_constant(std::uint16_t utf8_index) {
    return ConstantPool::intern<StringConstant>(string_constant_cache(), string_constant_lock(), utf8_index, [&](StringConstant& created) {
        created.tag = ConstantPoolTag::string;
        created.utf8_index = utf8_index;
    });
}

std::uint16_t ConstantPool::find_or_add_utf8(char const* text) {
    return find_or_add_utf8_text(std::string_view(text), [&] { return intern_utf8_string_constant(std::string(text)); });
}

std::uint16_t ConstantPool::find_or_add_utf8_string(std::string const& text) {
    return find_or_add_utf8_text(std::string_view(text), [&] { return intern_utf8_string_constant(text); });
}

std::uint16_t ConstantPool::find_or_add_string(std::uint16_t utf8_index) {
    return find_or_add(
        [&](std::shared_ptr<ConstantInfo> const& entry, std::size_t index) -> std::optional<std::uint16_t> {
            if (entry->tag != ConstantPoolTag::string || entry->as<StringConstant>()->utf8_index != utf8_index) {
                return std::nullopt;
            }
            return static_cast<std::uint16_t>(index);
        },
        [&] { return intern_string_constant(utf8_index); });
}

std::uint16_t ConstantPool::find_or_add_integer(std::int32_t value) {
    return find_or_add(
        [&](std::shared_ptr<ConstantInfo> const& entry, std::size_t index) -> std::optional<std::uint16_t> {
            if (entry->tag != ConstantPoolTag::integer || entry->as<IntegerConstant>()->value != value) {
                return std::nullopt;
            }
            return static_cast<std::uint16_t>(index);
        },
        [&] {
            return intern<IntegerConstant>(integer_constant_cache(), integer_constant_lock(), value, [&](IntegerConstant& created) {
                created.tag = ConstantPoolTag::integer;
                created.value = value;
            });
        });
}

std::uint16_t ConstantPool::find_or_add_long(std::int64_t value) {
    return find_or_add(
        [&](std::shared_ptr<ConstantInfo> const& entry, std::size_t index) -> std::optional<std::uint16_t> {
            if (entry->tag != ConstantPoolTag::long_64 || entry->as<LongConstant>()->value != value) {
                return std::nullopt;
            }
            return static_cast<std::uint16_t>(index);
        },
        [&] {
            return intern<LongConstant>(long_constant_cache(), long_constant_lock(), value, [&](LongConstant& created) {
                created.tag = ConstantPoolTag::long_64;
                created.value = value;
            });
        });
}

std::uint16_t ConstantPool::find_or_add_float(float value) {
    auto const bits = std::bit_cast<std::uint32_t>(value);
    return find_or_add(
        [&](std::shared_ptr<ConstantInfo> const& entry, std::size_t index) -> std::optional<std::uint16_t> {
            if (entry->tag != ConstantPoolTag::float_32 || std::bit_cast<std::uint32_t>(entry->as<FloatConstant>()->value) != bits) {
                return std::nullopt;
            }
            return static_cast<std::uint16_t>(index);
        },
        [&] {
            return intern<FloatConstant>(float_constant_cache(), float_constant_lock(), std::bit_cast<std::uint32_t>(value), [&](FloatConstant& created) {
                created.tag = ConstantPoolTag::float_32;
                created.value = value;
            });
        });
}

std::uint16_t ConstantPool::find_or_add_double(double value) {
    auto const bits = std::bit_cast<std::uint64_t>(value);
    return find_or_add(
        [&](std::shared_ptr<ConstantInfo> const& entry, std::size_t index) -> std::optional<std::uint16_t> {
            if (entry->tag != ConstantPoolTag::double_64 || std::bit_cast<std::uint64_t>(entry->as<DoubleConstant>()->value) != bits) {
                return std::nullopt;
            }
            return static_cast<std::uint16_t>(index);
        },
        [&] {
            return intern<DoubleConstant>(double_constant_cache(), double_constant_lock(), std::bit_cast<std::uint64_t>(value), [&](DoubleConstant& created) {
                created.tag = ConstantPoolTag::double_64;
                created.value = value;
            });
        });
}

std::uint16_t ConstantPool::find_or_add_class(std::uint16_t name_index) {
    return find_or_add(
        [&](std::shared_ptr<ConstantInfo> const& entry, std::size_t index) -> std::optional<std::uint16_t> {
            if (entry->tag != ConstantPoolTag::class_reference || entry->as<ClassNameConstant>()->name_index != name_index) {
                return std::nullopt;
            }
            return static_cast<std::uint16_t>(index);
        },
        [&] {
            return intern<ClassNameConstant>(class_constant_cache(), class_constant_lock(), name_index, [&](ClassNameConstant& created) {
                created.tag = ConstantPoolTag::class_reference;
                created.name_index = name_index;
            });
        });
}

std::uint16_t ConstantPool::find_or_add_name_and_type(std::uint16_t name_index, std::uint16_t descriptor_index) {
    return find_or_add(
        [&](std::shared_ptr<ConstantInfo> const& entry, std::size_t index) -> std::optional<std::uint16_t> {
            if (entry->tag != ConstantPoolTag::name_and_type) {
                return std::nullopt;
            }
            auto const* candidate = entry->as<NameAndTypeConstant>();
            if (candidate->name_index != name_index || candidate->descriptor_index != descriptor_index) {
                return std::nullopt;
            }
            return static_cast<std::uint16_t>(index);
        },
        [&] {
            auto const key = static_cast<std::uint32_t>(name_index) | (static_cast<std::uint32_t>(descriptor_index) << 16);
            return intern<NameAndTypeConstant>(name_and_type_constant_cache(), name_and_type_constant_lock(), key, [&](NameAndTypeConstant& created) {
                created.tag = ConstantPoolTag::name_and_type;
                created.name_index = name_index;
                created.descriptor_index = descriptor_index;
            });
        });
}

std::uint16_t ConstantPool::find_or_add_static_field_reference(std::uint16_t class_index, std::uint16_t name_and_type_index) {
    return find_or_add_field_reference<StaticFieldReferenceConstant, ConstantPoolTag::static_field>(class_index, name_and_type_index, static_field_reference_constant_cache(),
                                                                                                    static_field_reference_constant_lock());
}

std::uint16_t ConstantPool::find_or_add_static_method_reference(std::uint16_t class_index, std::uint16_t name_and_type_index) {
    return find_or_add_field_reference<StaticMethodReferenceConstant, ConstantPoolTag::static_method>(class_index, name_and_type_index, static_method_reference_constant_cache(),
                                                                                                      static_method_reference_constant_lock());
}

std::uint16_t ConstantPool::find_or_add_interface_method_reference(std::uint16_t class_index, std::uint16_t name_and_type_index) {
    return find_or_add_field_reference<InterfaceMethodReferenceConstant, ConstantPoolTag::interface_method>(class_index, name_and_type_index, interface_method_reference_constant_cache(),
                                                                                                            interface_method_reference_constant_lock());
}

std::uint16_t ConstantPool::find_or_add_instance_field_reference(std::uint16_t class_index, std::uint16_t name_and_type_index) {
    return find_or_add_field_reference<InstanceFieldReferenceConstant, ConstantPoolTag::instance_field>(class_index, name_and_type_index, instance_field_reference_constant_cache(),
                                                                                                        instance_field_reference_constant_lock());
}

}
