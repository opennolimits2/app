#include "engine/nlvm/virtual_machine_environment.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "engine/nlvm/double.hpp"
#include "engine/nlvm/float.hpp"
#include "engine/nlvm/matrix4x4f_nmo.hpp"
#include "engine/nlvm/native_object_initialization.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/nlvm_native.hpp"
#include "engine/nlvm/nlvm_native_math3d.hpp"
#include "engine/nlvm/print_stream_natives.hpp"
#include "engine/nlvm/vector3f_nmo.hpp"
#include "engine/nlvm/vector4f_nmo.hpp"
#include "engine/nlvm/vm_native_method.hpp"
#include "engine/nlvm/vm_native_method_run_function.hpp"
#include "engine/string_tools.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>

namespace engine::nlvm {
namespace {
constexpr std::uint32_t instance_native_flags = 0x100;

constexpr std::uint32_t static_native_flags = 0x108;

constexpr std::uint32_t static_access_flag = 8;
}

VirtualMachineEnvironment::VirtualMachineEnvironment(ClassFileCache* cache) : class_file_cache(IntrusivePointer<ClassFileCache>::retained(cache)) {
    register_lang_natives();
}

VirtualMachineEnvironment::~VirtualMachineEnvironment() = default;

VMNativeMethodRunFunction& VirtualMachineEnvironment::register_native(std::shared_ptr<std::string> const& class_name, char const* method_name,
                                                                      char const* signature, bool is_static, bool has_stack_words,
                                                                      std::uint32_t stack_words, NativeMethodObject* call_flag,
                                                                      void const* native_data, MethodInvoker invoke) {
    if (call_flag != nullptr) {
        auto known = false;
        for (auto const& retained : call_flags) {
            if (retained.get() == call_flag) {
                known = true;
                break;
            }
        }
        if (!known) {
            call_flags.push_back(IntrusivePointer<NativeMethodObject>::retained(call_flag));
        }
    }
    auto function_entry = std::make_unique<VMNativeMethodRunFunction>();
    if (call_flag != nullptr) {
        function_entry->call_flag = IntrusivePointer<NativeMethodObject>::retained(call_flag);
    }
    function_entry->class_name = class_name;
    function_entry->method_name = intern_string(method_name);
    function_entry->signature = intern_string(signature);
    function_entry->flags = is_static ? static_native_flags : instance_native_flags;
    function_entry->native_data = native_data;
    if (has_stack_words) {
        function_entry->stack_words = stack_words;
    }
    function_entry->has_stack_words = has_stack_words;
    function_entry->invoke = invoke;
    auto& registered = *function_entry;
    function_entry->next = std::move(first);
    first = std::move(function_entry);
    return registered;
}

void VirtualMachineEnvironment::register_entry(std::shared_ptr<std::string> const& class_name, char const* method_name, char const* signature,
                                               bool is_static, std::unique_ptr<VMNativeMethod>& entry) {
    ASSERT(entry != nullptr);
    ASSERT(class_name != nullptr);
    entry->class_name = class_name;
    entry->method_name = intern_string(method_name);
    entry->signature = intern_string(signature);
    entry->flags = is_static ? static_native_flags : instance_native_flags;
    entry->next = std::move(first);
    first = std::move(entry);
}

void VirtualMachineEnvironment::register_native_function(std::shared_ptr<std::string> const& class_name, char const* method_name,
                                                         char const* signature, bool is_static, NativeFunction function) {
    register_native(class_name, method_name, signature, is_static, false, 0, nullptr, nullptr, &invoke_native_run_function).native_function = function;
}

void VirtualMachineEnvironment::register_native_function_in_frame(std::shared_ptr<std::string> const& class_name, char const* method_name,
                                                                  char const* signature, bool is_static, NativeFunction function,
                                                                  std::uint32_t stack_words) {
    register_native(class_name, method_name, signature, is_static, true, stack_words, nullptr, nullptr, &invoke_native_run_function_in_frame)
        .native_function = function;
}

VMNativeMethod* VirtualMachineEnvironment::find(char const* class_name, char const* method_name, char const* signature, std::uint32_t flags) const {
    auto const wanted_flags = (flags & static_access_flag) == 0 ? instance_native_flags : static_native_flags;
    for (auto* entry = first.get(); entry != nullptr; entry = entry->next.get()) {
        if (entry->flags != wanted_flags) {
            continue;
        }
        if (!string_equals(*entry->class_name, class_name)) {
            continue;
        }
        if (!string_equals(*entry->method_name, method_name)) {
            continue;
        }
        if (!string_equals(*entry->signature, signature)) {
            continue;
        }
        return entry;
    }
    return nullptr;
}

void VirtualMachineEnvironment::report_unlinked(std::string const& class_name) const {
    for (auto const* entry = first.get(); entry != nullptr; entry = entry->next.get()) {
        if (*entry->class_name != class_name) {
            continue;
        }
        if (entry->linked) {
            continue;
        }
        log_warning("Native Method %s.%s%s not linked!\n", class_name.c_str(), entry->method_name->c_str(), entry->signature->c_str());
    }
}

namespace {
using native::nlvm_::lang::Double;

using native::nlvm_::lang::Float;

using native::nlvm_::lang::ObjectNatives;

using native::nlvm_::lang::PrintStreamNatives;

using native::nlvm_::lang::StringNatives;

using native::nlvm_::math3d::Matrix4x4f_::Matrix4x4fNMO;

using native::nlvm_::math3d::Vector3f_::Vector3fNMO;

using native::nlvm_::math3d::Vector4f_::Vector4fNMO;
}

void VirtualMachineEnvironment::register_lang_natives() {
    using namespace native::nlvm_::lang;
    using namespace native::nlvm_::math3d;
    auto const double_class = intern_string("nlvm/lang/Double");
    auto const float_class = intern_string("nlvm/lang/Float");
    auto const integer_class = intern_string("nlvm/lang/Integer");
    auto const math_class = intern_string("nlvm/lang/Math");
    auto const object_class = intern_string("nlvm/lang/Object");
    auto const print_stream_class = intern_string("nlvm/lang/PrintStream");
    auto const string_class = intern_string("nlvm/lang/String");
    auto const system_class = intern_string("nlvm/lang/System");
    auto const matrix4x4f_class = intern_string("nlvm/math3d/Matrix4x4f");
    auto const vector3f_class = intern_string("nlvm/math3d/Vector3f");
    auto const vector4f_class = intern_string("nlvm/math3d/Vector4f");
    auto const date_class = intern_string("nlvm/util/Date");
    IntrusivePointer const double_natives_owner(new Double());
    auto* const double_natives = double_natives_owner.get();
    register_native(double_class, "isNaN", "()Z", false, false, 0, double_natives, double_natives, &double_is_nan);
    register_native(double_class, "doubleToLongBits", "(D)J", true, false, 0, nullptr, nullptr, &double_double_to_long_bits);
    register_native(double_class, "longBitsToDouble", "(J)D", true, false, 0, nullptr, nullptr, &double_long_bits_to_double);
    register_native_function(double_class, "parseDouble", "(Lnlvm/lang/String;)D", true, &double_parse_double);
    IntrusivePointer const float_natives_owner(new Float());
    auto* const float_natives = float_natives_owner.get();
    register_native(float_class, "isNaN", "()Z", false, false, 0, float_natives, float_natives, &float_is_nan);
    register_native(float_class, "floatToIntBits", "(F)I", true, false, 0, nullptr, nullptr, &float_float_to_int_bits);
    register_native(float_class, "intBitsToFloat", "(I)F", true, false, 0, nullptr, nullptr, &float_int_bits_to_float);
    register_native_function(float_class, "parseFloat", "(Lnlvm/lang/String;)F", true, &float_parse_float);
    register_native_function(integer_class, "parseInt", "(Lnlvm/lang/String;)I", true, &integer_parse_int);
    register_native_function(math_class, "abs", "(D)D", true, &math_abs_double);
    register_native_function(math_class, "abs", "(F)F", true, &math_abs_float);
    register_native_function(math_class, "abs", "(I)I", true, &math_abs_int);
    register_native_function(math_class, "abs", "(J)J", true, &math_abs_long);
    register_native_function(math_class, "max", "(DD)D", true, &math_max_double);
    register_native_function(math_class, "max", "(FF)F", true, &math_max_float);
    register_native_function(math_class, "max", "(II)I", true, &math_max_int);
    register_native_function(math_class, "max", "(JJ)J", true, &math_max_long);
    register_native_function(math_class, "min", "(DD)D", true, &math_min_double);
    register_native_function(math_class, "min", "(FF)F", true, &math_min_float);
    register_native_function(math_class, "min", "(II)I", true, &math_min_int);
    register_native_function(math_class, "min", "(JJ)J", true, &math_min_long);
    register_native_function(math_class, "acos", "(D)D", true, &math_acos);
    register_native_function(math_class, "asin", "(D)D", true, &math_asin);
    register_native_function(math_class, "atan", "(D)D", true, &math_atan);
    register_native_function(math_class, "ceil", "(D)D", true, &math_ceil);
    register_native_function(math_class, "cos", "(D)D", true, &math_cos);
    register_native_function(math_class, "exp", "(D)D", true, &math_exp);
    register_native_function(math_class, "floor", "(D)D", true, &math_floor);
    register_native_function(math_class, "log", "(D)D", true, &math_log);
    register_native_function(math_class, "sin", "(D)D", true, &math_sin);
    register_native_function(math_class, "sqrt", "(D)D", true, &math_sqrt);
    register_native_function(math_class, "tan", "(D)D", true, &math_tan);
    register_native_function(math_class, "atan2", "(DD)D", true, &math_atan2);
    register_native_function(math_class, "pow", "(DD)D", true, &math_pow);
    register_native_function(math_class, "random", "()D", true, &math_random);
    register_native_function(math_class, "toRadians", "(D)D", true, &math_to_radians);
    register_native_function(math_class, "toDegrees", "(D)D", true, &math_to_degrees);
    IntrusivePointer const object_natives_owner(new ObjectNatives());
    auto* const object_natives = object_natives_owner.get();
    register_native_function_in_frame(object_class, "toString", "()Lnlvm/lang/String;", false, &object_to_string, 16);
    register_native(object_class, "hashCode", "()I", false, false, 0, object_natives, object_natives, &object_hash_code);
    IntrusivePointer const print_stream_natives_owner(new PrintStreamNatives());
    auto* const print_stream_natives = print_stream_natives_owner.get();
    register_native(print_stream_class, "print", "(Lnlvm/lang/String;)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_print_string);
    register_native(print_stream_class, "print", "(I)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_print_int);
    register_native(print_stream_class, "print", "(J)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_print_long);
    register_native(print_stream_class, "print", "(D)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_print_double);
    register_native(print_stream_class, "print", "(Z)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_print_boolean);
    register_native(print_stream_class, "print", "(F)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_print_float);
    register_native(print_stream_class, "print", "(C)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_print_char);
    register_native(print_stream_class, "print", "([C)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_print_char_array);
    register_native(print_stream_class, "print", "(Lnlvm/lang/Object;)V", false, true, 16, print_stream_natives, print_stream_natives, &print_stream_print_object);
    register_native(print_stream_class, "println", "(Lnlvm/lang/String;)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_println_string);
    register_native(print_stream_class, "println", "(I)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_println_int);
    register_native(print_stream_class, "println", "(J)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_println_long);
    register_native(print_stream_class, "println", "(D)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_println_double);
    register_native(print_stream_class, "println", "(Z)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_println_boolean);
    register_native(print_stream_class, "println", "(F)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_println_float);
    register_native(print_stream_class, "println", "(C)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_println_char);
    register_native(print_stream_class, "println", "([C)V", false, false, 0, print_stream_natives, print_stream_natives, &print_stream_println_char_array);
    register_native(print_stream_class, "println", "(Lnlvm/lang/Object;)V", false, true, 16, print_stream_natives, print_stream_natives, &print_stream_println_object);
    IntrusivePointer const string_natives_owner(new StringNatives());
    auto* const string_natives = string_natives_owner.get();
    register_native_function_in_frame(string_class, "valueOf", "(I)Lnlvm/lang/String;", true, &string_value_of_int, 16);
    register_native_function_in_frame(string_class, "valueOf", "(F)Lnlvm/lang/String;", true, &string_value_of_float, 16);
    register_native_function_in_frame(string_class, "valueOf", "(D)Lnlvm/lang/String;", true, &string_value_of_double, 16);
    register_native_function_in_frame(string_class, "valueOf", "(J)Lnlvm/lang/String;", true, &string_value_of_long, 16);
    register_native(string_class, "internalStrCmp", "(I[CI[CI)I", true, false, 0, string_natives, string_natives, &string_internal_str_cmp);
    register_native_function_in_frame(string_class, "bytesToChars", "([BLnlvm/lang/String;)[C", true, &string_bytes_to_chars, 16);
    register_native_function_in_frame(string_class, "getBytes", "(Lnlvm/lang/String;)[B", false, &string_get_bytes, 16);
    register_native(system_class, "currentTimeMillis", "()J", true, false, 0, nullptr, nullptr, &system_current_time_millis);
    register_native(system_class, "arraycopy", "(Lnlvm/lang/Object;ILnlvm/lang/Object;II)V", true, false, 0, nullptr, nullptr, &system_arraycopy);
    register_native(system_class, "exit", "(I)V", true, false, 0, nullptr, nullptr, &system_exit);
    register_native(system_class, "throwRuntimeException", "(Lnlvm/lang/String;)V", true, false, 0, nullptr, nullptr, &system_throw_runtime_exception);
    register_native_function_in_frame(system_class, "gc", "()V", true, &system_gc, 16);
    IntrusivePointer const matrix_natives_owner(new Matrix4x4fNMO());
    auto* const matrix_natives = matrix_natives_owner.get();
    register_native(matrix4x4f_class, "initIdentity", "()V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_init_identity);
    register_native(matrix4x4f_class, "initMatrix", "(Lnlvm/math3d/Matrix4x4f;)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_init_matrix);
    register_native(matrix4x4f_class, "initScal", "(FFF)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_init_scale_components);
    register_native(matrix4x4f_class, "initScal", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_init_scale_vector);
    register_native(matrix4x4f_class, "initTrans", "(FFF)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_init_translation_components);
    register_native(matrix4x4f_class, "initTrans", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_init_translation_vector);
    register_native(matrix4x4f_class, "initXRot", "(F)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_init_x_rotation);
    register_native(matrix4x4f_class, "initYRot", "(F)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_init_y_rotation);
    register_native(matrix4x4f_class, "initZRot", "(F)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_init_z_rotation);
    register_native(matrix4x4f_class, "getTrans", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_get_translation);
    register_native(matrix4x4f_class, "invert", "()Z", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_invert);
    register_native(matrix4x4f_class, "multRight", "(Lnlvm/math3d/Matrix4x4f;)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_mult_right);
    register_native(matrix4x4f_class, "multLeft", "(Lnlvm/math3d/Matrix4x4f;)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_mult_left);
    register_native(matrix4x4f_class, "multVector3Hg", "(Lnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_mult_vector3_homogeneous);
    register_native(matrix4x4f_class, "multVector3x3", "(Lnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_mult_vector3x3);
    register_native(matrix4x4f_class, "multVector", "(Lnlvm/math3d/Vector4f;Lnlvm/math3d/Vector4f;)V", false, false, 0, matrix_natives, matrix_natives, &matrix4x4f_mult_vector);
    IntrusivePointer const vector3_natives_owner(new Vector3fNMO());
    auto* const vector3_natives = vector3_natives_owner.get();
    register_native(vector3f_class, "setZero", "()V", false, false, 0, vector3_natives, vector3_natives, &vector3f_set_zero);
    register_native(vector3f_class, "set", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_set_vector);
    register_native(vector3f_class, "set", "(F)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_set_scalar);
    register_native(vector3f_class, "set", "(FFF)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_set_components);
    register_native(vector3f_class, "add", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_add_vector);
    register_native(vector3f_class, "add", "(F)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_add_scalar);
    register_native(vector3f_class, "sub", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_sub_vector);
    register_native(vector3f_class, "sub", "(F)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_sub_scalar);
    register_native(vector3f_class, "mul", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_mul_vector);
    register_native(vector3f_class, "mul", "(F)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_mul_scalar);
    register_native(vector3f_class, "div", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_div_vector);
    register_native(vector3f_class, "div", "(F)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_div_scalar);
    register_native(vector3f_class, "normalize", "()F", false, false, 0, vector3_natives, vector3_natives, &vector3f_normalize);
    register_native(vector3f_class, "cross", "(Lnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_cross);
    register_native(vector3f_class, "dot", "(Lnlvm/math3d/Vector3f;)F", false, false, 0, vector3_natives, vector3_natives, &vector3f_dot);
    register_native(vector3f_class, "length", "()F", false, false, 0, vector3_natives, vector3_natives, &vector3f_length);
    register_native(vector3f_class, "sqrLength", "()F", false, false, 0, vector3_natives, vector3_natives, &vector3f_sqr_length);
    register_native(vector3f_class, "distance", "(Lnlvm/math3d/Vector3f;)F", false, false, 0, vector3_natives, vector3_natives, &vector3f_distance);
    register_native(vector3f_class, "sqrDistance", "(Lnlvm/math3d/Vector3f;)F", false, false, 0, vector3_natives, vector3_natives, &vector3f_sqr_distance);
    register_native(vector3f_class, "lerp", "(FLnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;)V", false, false, 0, vector3_natives, vector3_natives, &vector3f_lerp);
    IntrusivePointer const vector4_natives_owner(new Vector4fNMO());
    auto* const vector4_natives = vector4_natives_owner.get();
    register_native(vector4f_class, "setZero", "()V", false, false, 0, vector4_natives, vector4_natives, &vector4f_set_zero);
    register_native(vector4f_class, "set", "(Lnlvm/math3d/Vector4f;)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_set_vector);
    register_native(vector4f_class, "set", "(Lnlvm/math3d/Vector3f;F)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_set_vector3f_and_w);
    register_native(vector4f_class, "set", "(F)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_set_scalar);
    register_native(vector4f_class, "set", "(FFFF)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_set_components);
    register_native(vector4f_class, "add", "(Lnlvm/math3d/Vector4f;)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_add_vector);
    register_native(vector4f_class, "add", "(F)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_add_scalar);
    register_native(vector4f_class, "sub", "(Lnlvm/math3d/Vector4f;)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_sub_vector);
    register_native(vector4f_class, "sub", "(F)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_sub_scalar);
    register_native(vector4f_class, "mul", "(Lnlvm/math3d/Vector4f;)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_mul_vector);
    register_native(vector4f_class, "mul", "(F)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_mul_scalar);
    register_native(vector4f_class, "div", "(Lnlvm/math3d/Vector4f;)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_div_vector);
    register_native(vector4f_class, "div", "(F)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_div_scalar);
    register_native(vector4f_class, "lerp", "(FLnlvm/math3d/Vector4f;Lnlvm/math3d/Vector4f;)V", false, false, 0, vector4_natives, vector4_natives, &vector4f_lerp);
    register_native(vector4f_class, "dot", "(Lnlvm/math3d/Vector4f;)F", false, false, 0, vector4_natives, vector4_natives, &vector4f_dot);
    register_native_function(date_class, "internGetCurrentUnixTime", "()J", true, &date_intern_get_current_unix_time);
    register_native_function(date_class, "internConvertUnixTimeToFields", "(J)J", true, &date_intern_convert_unix_time_to_fields);
}
}
