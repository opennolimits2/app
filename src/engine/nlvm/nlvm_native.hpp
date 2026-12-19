#pragma once

#include "engine/ref_object.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
enum class LogLevel : std::uint8_t;
}

namespace engine::nlvm::native::nlvm_::lang {

struct ObjectNatives : NativeMethodObject {};

struct StringNatives : NativeMethodObject {};

void double_parse_double(VMState* state);
void float_parse_float(VMState* state);
void integer_parse_int(VMState* state);
void object_to_string(VMState* state);
void string_value_of_int(VMState* state);
void string_value_of_float(VMState* state);
void string_value_of_double(VMState* state);
void string_value_of_long(VMState* state);
void string_bytes_to_chars(VMState* state);
void string_get_bytes(VMState* state);
void date_intern_get_current_unix_time(VMState* state);
void date_intern_convert_unix_time_to_fields(VMState* state);
void system_gc(VMState* state);

void print_stream_print_string(VMState* state, RuntimeMethod const* method);
void print_stream_print_int(VMState* state, RuntimeMethod const* method);
void print_stream_print_long(VMState* state, RuntimeMethod const* method);
void print_stream_print_double(VMState* state, RuntimeMethod const* method);
void print_stream_print_boolean(VMState* state, RuntimeMethod const* method);
void print_stream_print_float(VMState* state, RuntimeMethod const* method);
void print_stream_print_char(VMState* state, RuntimeMethod const* method);
void print_stream_print_char_array(VMState* state, RuntimeMethod const* method);
void print_stream_print_object(VMState* state, RuntimeMethod const* method);
void print_stream_println_string(VMState* state, RuntimeMethod const* method);
void print_stream_println_int(VMState* state, RuntimeMethod const* method);
void print_stream_println_long(VMState* state, RuntimeMethod const* method);
void print_stream_println_double(VMState* state, RuntimeMethod const* method);
void print_stream_println_boolean(VMState* state, RuntimeMethod const* method);
void print_stream_println_float(VMState* state, RuntimeMethod const* method);
void print_stream_println_char(VMState* state, RuntimeMethod const* method);
void print_stream_println_char_array(VMState* state, RuntimeMethod const* method);
void print_stream_println_object(VMState* state, RuntimeMethod const* method);
void system_current_time_millis(VMState* state, RuntimeMethod const* method);
void system_arraycopy(VMState* state, RuntimeMethod const* method);
void system_exit(VMState* state, RuntimeMethod const* method);
void system_throw_runtime_exception(VMState* state, RuntimeMethod const* method);

void math_abs_double(VMState* state);
void math_abs_float(VMState* state);
void math_abs_int(VMState* state);
void math_abs_long(VMState* state);
void math_max_double(VMState* state);
void math_max_float(VMState* state);
void math_max_int(VMState* state);
void math_max_long(VMState* state);
void math_min_double(VMState* state);
void math_min_float(VMState* state);
void math_min_int(VMState* state);
void math_min_long(VMState* state);
void math_acos(VMState* state);
void math_asin(VMState* state);
void math_atan(VMState* state);
void math_ceil(VMState* state);
void math_cos(VMState* state);
void math_exp(VMState* state);
void math_floor(VMState* state);
void math_log(VMState* state);
void math_sin(VMState* state);
void math_sqrt(VMState* state);
void math_tan(VMState* state);
void math_atan2(VMState* state);
void math_pow(VMState* state);
void math_random(VMState* state);
void math_to_radians(VMState* state);
void math_to_degrees(VMState* state);

void double_is_nan(VMState* state, RuntimeMethod const* method);
void double_double_to_long_bits(VMState* state, RuntimeMethod const* method);
void double_long_bits_to_double(VMState* state, RuntimeMethod const* method);
void float_is_nan(VMState* state, RuntimeMethod const* method);
void float_float_to_int_bits(VMState* state, RuntimeMethod const* method);
void float_int_bits_to_float(VMState* state, RuntimeMethod const* method);
void object_hash_code(VMState* state, RuntimeMethod const* method);
void string_internal_str_cmp(VMState* state, RuntimeMethod const* method);

}
