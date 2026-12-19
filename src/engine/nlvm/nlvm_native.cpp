#include "engine/nlvm/double.hpp"
#include "engine/nlvm/float.hpp"

#include "engine/scalar_math.hpp"
#include "engine/system.hpp"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <string>

namespace engine::nlvm::native::nlvm_::lang {
namespace {

template <typename Integer>
Integer wrapping_absolute(Integer value) {
    using Unsigned = std::make_unsigned_t<Integer>;
    if (value < 0) {
        return static_cast<Integer>(Unsigned{0} - static_cast<Unsigned>(value));
    }
    return value;
}
}

void math_abs_double(VMState* state) {
    state->native_push_double(std::fabs(state->native_pop_double()));
}

void math_abs_float(VMState* state) {
    state->native_push_float(std::fabs(state->native_pop_float()));
}

void math_abs_int(VMState* state) {
    state->native_push_int(wrapping_absolute(state->native_pop_int()));
}

void math_abs_long(VMState* state) {
    state->native_push_long(wrapping_absolute(state->native_pop_long()));
}

void math_max_double(VMState* state) {
    auto const right = state->native_pop_double();
    auto const left = state->native_pop_double();
    state->native_push_double(left < right ? right : left);
}

void math_max_float(VMState* state) {
    auto const right = state->native_pop_float();
    auto const left = state->native_pop_float();
    state->native_push_float(left < right ? right : left);
}

void math_max_int(VMState* state) {
    auto const right = state->native_pop_int();
    auto const left = state->native_pop_int();
    state->native_push_int(left > right ? left : right);
}

void math_max_long(VMState* state) {
    auto const right = state->native_pop_long();
    auto const left = state->native_pop_long();
    state->native_push_long(left > right ? left : right);
}

void math_min_double(VMState* state) {
    auto const right = state->native_pop_double();
    auto const left = state->native_pop_double();
    state->native_push_double(right < left ? right : left);
}

void math_min_float(VMState* state) {
    auto const right = state->native_pop_float();
    auto const left = state->native_pop_float();
    state->native_push_float(right < left ? right : left);
}

void math_min_int(VMState* state) {
    auto const right = state->native_pop_int();
    auto const left = state->native_pop_int();
    state->native_push_int(right < left ? right : left);
}

void math_min_long(VMState* state) {
    auto const right = state->native_pop_long();
    auto const left = state->native_pop_long();
    state->native_push_long(right < left ? right : left);
}

void math_acos(VMState* state) {
    state->native_push_double(std::acos(state->native_pop_double()));
}

void math_asin(VMState* state) {
    state->native_push_double(std::asin(state->native_pop_double()));
}

void math_atan(VMState* state) {
    state->native_push_double(std::atan(state->native_pop_double()));
}

void math_ceil(VMState* state) {
    state->native_push_double(std::ceil(state->native_pop_double()));
}

void math_cos(VMState* state) {
    state->native_push_double(std::cos(state->native_pop_double()));
}

void math_exp(VMState* state) {
    state->native_push_double(std::exp(state->native_pop_double()));
}

void math_floor(VMState* state) {
    state->native_push_double(std::floor(state->native_pop_double()));
}

void math_log(VMState* state) {
    state->native_push_double(std::log(state->native_pop_double()));
}

void math_sin(VMState* state) {
    state->native_push_double(std::sin(state->native_pop_double()));
}

void math_sqrt(VMState* state) {
    state->native_push_double(std::sqrt(state->native_pop_double()));
}

void math_tan(VMState* state) {
    state->native_push_double(std::tan(state->native_pop_double()));
}

void math_atan2(VMState* state) {
    auto const x = state->native_pop_double();
    auto const y = state->native_pop_double();
    state->native_push_double(std::atan2(y, x));
}

void math_pow(VMState* state) {
    auto const exponent = state->native_pop_double();
    auto const base = state->native_pop_double();
    state->native_push_double(std::pow(base, exponent));
}

void math_random(VMState* state) {
    auto* machine = state->virtual_machine;
    auto const high = std::int64_t{machine->random_bits(26)} << 27;
    auto const low = std::int64_t{machine->random_bits(27)};
    state->native_push_double(static_cast<double>(high + low) * 0x1p-53);
}

void math_to_radians(VMState* state) {
    state->native_push_double(engine::radians(state->native_pop_double()));
}

void math_to_degrees(VMState* state) {
    state->native_push_double(state->native_pop_double() * 0x1.ca5dc1a63c1f8p5);
}

void system_gc(VMState* state) {
    state->virtual_machine->collect_garbage_if_pending();
    state->native_return_void();
}

void system_current_time_millis(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    state->native_push_long(static_cast<std::int64_t>(static_cast<std::uint32_t>(System::milliseconds())));
    state->native_method = nullptr;
}

void date_intern_get_current_unix_time(VMState* state) {
    state->native_push_long(static_cast<std::int64_t>(std::time(nullptr)));
}

void date_intern_convert_unix_time_to_fields(VMState* state) {
    auto const time = static_cast<std::time_t>(state->native_pop_long());
    std::tm local{};
    System::current_local_time(&time, &local, nullptr, nullptr);
    auto const fields = (static_cast<std::uint32_t>(local.tm_sec) & 0x3f) | (static_cast<std::uint32_t>(local.tm_min) & 0x3f) << 6 |
                        (static_cast<std::uint32_t>(local.tm_hour) & 0x1f) << 12 | (static_cast<std::uint32_t>(local.tm_wday) & 0x7) << 17 |
                        (static_cast<std::uint32_t>(local.tm_mday) & 0x1f) << 20 | (static_cast<std::uint32_t>(local.tm_mon) & 0xf) << 25;
    state->native_push_long(static_cast<std::int64_t>(fields) | static_cast<std::int64_t>(local.tm_year) << 29);
}

void system_throw_runtime_exception(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const handle = state->native_pop_reference();
    std::string message;
    if (handle != 0) {
        state->native_get_utf8_string(handle, &message);
    }
    state->native_method = nullptr;
    throw_runtime_exception_at_current_instruction(state, message.c_str());
}

void double_is_nan(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const* native = &method->native_object<Double>();
    auto const handle = state->native_pop_reference();
    auto const value = state->native_get_double_field(handle, &native->value);
    state->native_push_int(std::isnan(value) ? 1 : 0);
    state->native_method = nullptr;
}

void double_double_to_long_bits(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const value = state->native_pop_double();
    state->native_push_long(std::isnan(value) ? 0x7ff8000000000000 : std::bit_cast<std::int64_t>(value));
    state->native_method = nullptr;
}

void double_long_bits_to_double(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    state->native_push_double(std::bit_cast<double>(state->native_pop_long()));
    state->native_method = nullptr;
}

void float_is_nan(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const* native = &method->native_object<Float>();
    auto const handle = state->native_pop_reference();
    auto const value = state->native_get_float_field(handle, &native->value);
    state->native_push_int(std::isnan(value) ? 1 : 0);
    state->native_method = nullptr;
}

void float_float_to_int_bits(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const value = state->native_pop_float();
    state->native_push_int(std::isnan(value) ? 0x7fc00000 : std::bit_cast<std::int32_t>(value));
    state->native_method = nullptr;
}

void float_int_bits_to_float(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    state->native_push_float(std::bit_cast<float>(state->native_pop_int()));
    state->native_method = nullptr;
}

void object_hash_code(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    state->native_push_int(std::bit_cast<std::int32_t>(state->native_pop_reference()));
    state->native_method = nullptr;
}

void string_internal_str_cmp(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    NativeContext const context{.state = state};
    auto const second_offset = state->native_pop_int();
    auto const second = state->native_pop_reference();
    auto const first_offset = state->native_pop_int();
    auto const first = state->native_pop_reference();
    auto const count = state->native_pop_int();
    if (first_offset < 0 || second_offset < 0 || count < 0) {
        throw_illegal_argument_exception(&context, "negative value");
    }
    auto const* const left_words = state->native_array_words(first);
    auto const* const right_words = state->native_array_words(second);
    std::int32_t order = 0;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const left = load_element<std::uint16_t>(left_words, static_cast<std::uint32_t>(first_offset) + static_cast<std::size_t>(index));
        auto const right = load_element<std::uint16_t>(right_words, static_cast<std::uint32_t>(second_offset) + static_cast<std::size_t>(index));
        if (left != right) {
            order = left < right ? -1 : 1;
            break;
        }
    }
    state->native_push_int(order);
    state->native_method = nullptr;
}
}
