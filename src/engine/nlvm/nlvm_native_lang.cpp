#include "engine/nlvm/print_stream_natives.hpp"

#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/nlvm/nlvm_native.hpp"
#include "engine/nlvm/object_lock.hpp"
#include "engine/nlvm/protected_reference.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_array_class.hpp"
#include "engine/nlvm/vm_built_in_type_array_class.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_exception.hpp"
#include "engine/nlvm/vm_memory.hpp"
#include "engine/nlvm/vm_reference_type_array_class.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scoped_temp_string.hpp"
#include "engine/string_w.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <limits>
#include <string>
#include <vector>

namespace engine::nlvm {
MethodReference& to_string_method() {
    static MethodReference method("toString", "()Lnlvm/lang/String;");
    return method;
}
}

namespace engine::nlvm::native::nlvm_::lang {
namespace {

constexpr auto null_text = "null";

constexpr PrintStreamNatives::PrintFormats PRINT_FORMATS{.text = "%ls", .integer = "%d", .character = "%lc", .null_text = null_text};
constexpr PrintStreamNatives::PrintFormats PRINTLN_FORMATS{
    .text = "%ls\n", .integer = "%d\n", .character = "%lc\n", .null_text = "null\n"};

}

void PrintStreamNatives::print_object(VMState* state, PrintFormats const& formats) const {
    auto const stream = state->native_get_this_reference();
    auto const argument = state->native_get_reference_argument(1);
    if (argument.handle == 0) {
        auto const level = output_level(state, stream.handle);
        log_leveled(level, formats.null_text);
        state->native_return_void();
        return;
    }
    state->native_push_reference(argument);
    state->native_invoke_virtual_method(&to_string_method());
    auto const result = state->native_pop_protected_reference();
    if (result.handle == 0) {
        auto const level = output_level(state, stream.handle);
        log_leveled(level, formats.null_text);
    } else {
        ScopedTempString text;
        state->native_get_string(result.handle, &text.string());
        text.string().remove_null_characters();
        log_text(state, stream.handle, formats.text, text.string());
    }
    state->native_return_void();
}

namespace {

void parse_text_into(VMState* state, ScopedTempString& text, NativeContext const& context) {
    auto const handle = state->native_pop_reference();
    if (handle == 0) {
        throw_illegal_argument_exception(&context, "str is null");
    }
    state->native_get_string(handle, &text.string());
    text.string().trim();
}

}

void double_parse_double(VMState* state) {
    NativeContext const context{.state = state};
    ScopedTempString text;
    parse_text_into(state, text, context);
    double value;
    if (text.string().equals(L"NaN") || text.string().equals(L"+NaN") || text.string().equals(L"-NaN")) {
        value = signaling_not_a_number();
    } else if (text.string().equals(L"+Infinity") || text.string().equals(L"Infinity")) {
        value = std::numeric_limits<double>::infinity();
    } else if (text.string().equals(L"-Infinity")) {
        value = -std::numeric_limits<double>::infinity();
    } else {
        if (text.string().ends_with_type_marker()) {
            text.string().resize(text.string().size() - 1);
        }
        wchar_t* end = nullptr;
        {
            ClassicLocaleScope const locale;
            value = std::wcstod(text.string().characters, &end);
        }
        if (end != text.string().characters + text.string().length) {
            throw_native_error(&context, "NumberFormatException");
        }
    }
    state->native_push_double(value);
}

void float_parse_float(VMState* state) {
    NativeContext const context{.state = state};
    ScopedTempString text;
    parse_text_into(state, text, context);
    float value;
    if (text.string().equals(L"NaN") || text.string().equals(L"+NaN") || text.string().equals(L"-NaN")) {
        value = signaling_not_a_number_float();
    } else if (text.string().equals(L"+Infinity") || text.string().equals(L"Infinity")) {
        value = std::numeric_limits<float>::infinity();
    } else if (text.string().equals(L"-Infinity")) {
        value = -std::numeric_limits<float>::infinity();
    } else {
        if (text.string().ends_with_type_marker()) {
            text.string().resize(text.string().size() - 1);
        }
        wchar_t* end = nullptr;
        {
            ClassicLocaleScope const locale;
            value = std::wcstof(text.string().characters, &end);
        }
        if (end != text.string().characters + text.string().length) {
            throw_native_error(&context, "NumberFormatException");
        }
    }
    state->native_push_float(value);
}

void integer_parse_int(VMState* state) {
    NativeContext const context{.state = state};
    ScopedTempString text;
    state->native_get_string(state->native_pop_reference(), &text.string());
    auto const length = text.string().length;
    if (length == 0) {
        throw_native_error(&context, "NumberFormatException");
    }
    auto const* const characters = text.string().characters;
    std::uint32_t magnitude = 0;
    bool negative = false;
    bool seen_nonzero_digit = false;
    for (std::size_t index = 0; index < length; ++index) {
        auto const character = characters[index];
        if (character >= L'1' && character <= L'9') {
            seen_nonzero_digit = true;
            if (static_cast<std::int32_t>(magnitude) > INT32_MAX / 10) {
                throw_native_error(&context, "NumberFormatException");
            }
            magnitude *= 10;
            auto const digit = static_cast<std::int32_t>(character - L'0');
            auto const fits = negative ? static_cast<std::int32_t>(0u - magnitude) >= INT32_MIN + digit
                                       : static_cast<std::int32_t>(magnitude) <= INT32_MAX - static_cast<std::int32_t>(character);
            if (!fits) {
                throw_native_error(&context, "NumberFormatException");
            }
            magnitude += static_cast<std::uint32_t>(digit);
        } else if (character == L'0') {
            if (seen_nonzero_digit) {
                if (static_cast<std::int32_t>(magnitude) > INT32_MAX / 10) {
                    throw_native_error(&context, "NumberFormatException");
                }
                magnitude *= 10;
            }
        } else if (index == 0 && (character == L'+' || character == L'-')) {
            negative = character == L'-';
        } else {
            throw_native_error(&context, "NumberFormatException");
        }
    }
    state->native_push_int(static_cast<std::int32_t>(negative ? 0u - magnitude : magnitude));
}

void object_to_string(VMState* state) {
    auto const object = state->native_get_this_reference();
    ScopedTempString text;
    text.string().format("0x%x", object.handle);
    auto const result = state->native_create_string(text.string());
    state->native_return_reference(result);
}

void string_value_of_int(VMState* state) {
    auto const value = state->native_get_int_argument(0);
    ScopedTempString text;
    text.string().format("%d", value);
    auto const result = state->native_create_string(text.string());
    state->native_return_reference(result);
}

void string_value_of_float(VMState* state) {
    auto const value = state->native_get_float_argument(0);
    ScopedTempString text;
    text.string().assign_float_text(value);
    auto const result = state->native_create_string(text.string());
    state->native_return_reference(result);
}

void string_value_of_double(VMState* state) {
    auto const value = state->native_get_double_argument(0);
    ScopedTempString text;
    text.string().assign_double_text(value);
    auto const result = state->native_create_string(text.string());
    state->native_return_reference(result);
}

void string_value_of_long(VMState* state) {
    auto const value = state->native_get_long_argument(0);
    ScopedTempString text;
    text.string().assign_long_text(value);
    auto const result = state->native_create_string(text.string());
    state->native_return_reference(result);
}

void string_bytes_to_chars(VMState* state) {
    NativeContext const context{.state = state};
    auto const charset = state->native_get_reference_argument(1);
    auto const bytes = state->native_get_reference_argument(0);
    ProtectedReference result;
    ScopedTempString charset_name;
    if (charset.handle != 0) {
        state->native_get_string(charset.handle, &charset_name.string());
    }
    if (!charset_name.string().equals(L"UTF-8")) {
        throw_native_error(&context, "UnsupportedEncodingException");
    }
    if (bytes.handle != 0) {
        std::vector<std::uint8_t> encoded;
        state->native_get_byte_array(bytes.handle, &encoded);
        StringW decoded;
        decoded.assign_utf8_string(std::string(encoded.begin(), encoded.end()));
        result = state->native_create_char_array(decoded);
    }
    state->native_return_reference(result);
}

void string_get_bytes(VMState* state) {
    NativeContext const context{.state = state};
    ProtectedReference result;
    auto const charset = state->native_get_reference_argument(1);
    auto const self = state->native_get_this_reference();
    ScopedTempString charset_name;
    if (charset.handle != 0) {
        state->native_get_string(charset.handle, &charset_name.string());
    }
    if (!charset_name.string().equals(L"UTF-8")) {
        throw_native_error(&context, "UnsupportedEncodingException");
    }
    std::string encoded;
    state->native_get_utf8_string(self.handle, &encoded);
    if (encoded.size() < INT32_MAX) {
        result = state->native_create_byte_array(static_cast<std::int32_t>(encoded.size()), reinterpret_cast<std::uint8_t const*>(encoded.data()));
    }
    state->native_return_reference(result);
}

void print_stream_print_string(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_string(state, PRINT_FORMATS);
    state->native_method = nullptr;
}

void print_stream_print_int(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_int(state, PRINT_FORMATS);
    state->native_method = nullptr;
}

void print_stream_print_long(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_long(state, PRINT_FORMATS);
    state->native_method = nullptr;
}

void print_stream_print_double(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_double(state, PRINT_FORMATS);
    state->native_method = nullptr;
}

void print_stream_print_boolean(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_boolean(state, PRINT_FORMATS);
    state->native_method = nullptr;
}

void print_stream_print_float(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_float(state, PRINT_FORMATS);
    state->native_method = nullptr;
}

void print_stream_print_char(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_character(state, PRINT_FORMATS);
    state->native_method = nullptr;
}

void print_stream_print_char_array(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_character_array(state, PRINT_FORMATS);
    state->native_method = nullptr;
}

void print_stream_print_object(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    method->native_object<PrintStreamNatives>().print_object(state, PRINT_FORMATS);
}

void print_stream_println_string(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_string(state, PRINTLN_FORMATS);
    state->native_method = nullptr;
}

void print_stream_println_int(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_int(state, PRINTLN_FORMATS);
    state->native_method = nullptr;
}

void print_stream_println_long(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_long(state, PRINTLN_FORMATS);
    state->native_method = nullptr;
}

void print_stream_println_double(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_double(state, PRINTLN_FORMATS);
    state->native_method = nullptr;
}

void print_stream_println_boolean(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_boolean(state, PRINTLN_FORMATS);
    state->native_method = nullptr;
}

void print_stream_println_float(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_float(state, PRINTLN_FORMATS);
    state->native_method = nullptr;
}

void print_stream_println_char(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_character(state, PRINTLN_FORMATS);
    state->native_method = nullptr;
}

void print_stream_println_char_array(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_object<PrintStreamNatives>().print_character_array(state, PRINTLN_FORMATS);
    state->native_method = nullptr;
}

void print_stream_println_object(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    method->native_object<PrintStreamNatives>().print_object(state, PRINTLN_FORMATS);
}

namespace {
template <typename Element>
void copy_elements(std::uint32_t* destination_words, std::uint32_t* source_words, std::uint32_t destination_position,
                   std::uint32_t source_position, std::uint32_t length, bool disjoint, bool backward) {
    if (disjoint) {
        std::memcpy(array_elements(destination_words) + std::size_t{destination_position} * sizeof(Element),
                    array_elements(source_words) + std::size_t{source_position} * sizeof(Element), std::size_t{length} * sizeof(Element));
        return;
    }
    if (backward) {
        for (auto count = length; count > 0; --count) {
            store_element(destination_words, std::size_t{destination_position} + count - 1,
                          load_element<Element>(source_words, std::size_t{source_position} + count - 1));
        }
        return;
    }
    for (std::uint32_t index = 0; index < length; ++index) {
        store_element(destination_words, std::size_t{destination_position} + index, load_element<Element>(source_words, std::size_t{source_position} + index));
    }
}

void copy_references(VMState* state, NativeContext const& context, std::uint32_t* destination_words, std::uint32_t* source_words,
                     std::uint32_t destination_position, std::uint32_t source_position, std::uint32_t length, bool backward,
                     VMClass const* component) {
    auto* const destination = destination_words + array_elements_word + destination_position;
    auto const* const source = source_words + array_elements_word + source_position;
    auto const accepts = [&](std::uint32_t handle) {
        auto const* const handle_class = state->native_class(handle);
        return component->is_interface ? handle_class->implements(component) : handle_class->derives_from(component);
    };
    if (backward) {
        for (auto count = length; count > 0; --count) {
            auto const value = source[count - 1];
            if (value != 0 && !accepts(value)) {
                throw_native_error(&context, array_store_exception_name());
            }
            destination[count - 1] = value;
        }
        return;
    }
    for (std::uint32_t index = 0; index < length; ++index) {
        auto const value = source[index];
        if (value != 0 && !accepts(value)) {
            throw_native_error(&context, array_store_exception_name());
        }
        destination[index] = value;
    }
}

void copy_arrays(VMState* state, std::int32_t length, std::int32_t destination_position, std::uint32_t destination_handle,
                 std::int32_t source_position, std::uint32_t source_handle) {
    NativeContext const context{.state = state};
    auto const source = state->native_lock_object(source_handle);
    auto const destination = state->native_lock_object(destination_handle);
    auto* const source_words = source.words;
    auto* const destination_words = destination.words;
    auto* const source_class = load_value<VMClass*>(source_words);
    auto* const destination_class = load_value<VMClass*>(destination_words);
    auto const* const source_array = source_class->as_array_class();
    auto const* const destination_array = destination_class->as_array_class();
    if (source_array == nullptr || destination_array == nullptr) {
        throw_native_error(&context, null_pointer_exception_name());
    }
    if (source_position < 0 || destination_position < 0 || length < 0) {
        throw_native_error(&context, index_out_of_bounds_exception_name());
    }
    auto const source_end = static_cast<std::uint32_t>(source_position) + static_cast<std::uint32_t>(length);
    if (source_end > source_words[ARRAY_LENGTH_WORD]) {
        throw_native_error(&context, index_out_of_bounds_exception_name());
    }
    auto const destination_end = static_cast<std::uint32_t>(destination_position) + static_cast<std::uint32_t>(length);
    if (destination_end > destination_words[ARRAY_LENGTH_WORD]) {
        throw_native_error(&context, index_out_of_bounds_exception_name());
    }
    bool backward;
    bool disjoint;
    if (source_handle == destination_handle) {
        if (static_cast<std::uint32_t>(destination_position) < static_cast<std::uint32_t>(source_position) ||
            std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(destination_position)) >= std::bit_cast<std::int32_t>(source_end)) {
            backward = false;
            disjoint = static_cast<std::uint32_t>(source_position) < static_cast<std::uint32_t>(destination_position) ||
                       std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(source_position)) >= std::bit_cast<std::int32_t>(destination_end);
        } else {
            disjoint = false;
            backward = true;
        }
    } else {
        backward = false;
        disjoint = true;
    }
    auto const* const primitive_source = source_class->as_built_in_type_array_class();
    auto const unsigned_destination = static_cast<std::uint32_t>(destination_position);
    auto const unsigned_source = static_cast<std::uint32_t>(source_position);
    auto const unsigned_length = static_cast<std::uint32_t>(length);
    if (primitive_source != nullptr) {
        auto const* const primitive_destination = destination_class->as_built_in_type_array_class();
        if (primitive_destination == nullptr || primitive_source->element_type != primitive_destination->element_type) {
            throw_native_error(&context, array_store_exception_name());
        }
        switch (primitive_source->element_type) {
            case PrimitiveArrayElementType::boolean_value:
            case PrimitiveArrayElementType::byte_value:
                copy_elements<std::uint8_t>(destination_words, source_words, unsigned_destination, unsigned_source, unsigned_length, disjoint,
                                            backward);
                break;
            case PrimitiveArrayElementType::character:
            case PrimitiveArrayElementType::short_value:
                copy_elements<std::uint16_t>(destination_words, source_words, unsigned_destination, unsigned_source, unsigned_length,
                                             disjoint, backward);
                break;
            case PrimitiveArrayElementType::float_value:
            case PrimitiveArrayElementType::integer:
                copy_elements<std::uint32_t>(destination_words, source_words, unsigned_destination, unsigned_source, unsigned_length,
                                             disjoint, backward);
                break;
            case PrimitiveArrayElementType::double_value:
            case PrimitiveArrayElementType::long_value:
                copy_elements<std::uint64_t>(destination_words, source_words, unsigned_destination, unsigned_source, unsigned_length,
                                             disjoint, backward);
                break;
        }
        return;
    }
    auto const* const object_source = source_class->as_reference_type_array_class();
    auto const* const object_destination = destination_class->as_reference_type_array_class();
    if (object_source == nullptr || object_destination == nullptr) {
        throw_native_error(&context, array_store_exception_name());
    }
    copy_references(state, context, destination_words, source_words, unsigned_destination, unsigned_source, unsigned_length, backward,
                    object_destination->component_class);
}
}

void system_arraycopy(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const length = state->native_pop_int();
    auto const destination_position = state->native_pop_int();
    auto const destination_handle = state->native_pop_reference();
    auto const source_position = state->native_pop_int();
    auto const source_handle = state->native_pop_reference();
    copy_arrays(state, length, destination_position, destination_handle, source_position, source_handle);
    state->native_method = nullptr;
}

void system_exit(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const code = state->native_pop_int();
    throw VMRuntimeException(code);
}
}
