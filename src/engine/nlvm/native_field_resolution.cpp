#include "engine/nlvm/native_field_resolution.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/double.hpp"
#include "engine/nlvm/float.hpp"
#include "engine/nlvm/matrix4x4f_fields.hpp"
#include "engine/nlvm/print_stream_natives.hpp"
#include "engine/nlvm/vector3f_fields.hpp"
#include "engine/nlvm/vector4f_fields.hpp"

#include <cstdint>

namespace engine::nlvm {

MethodReference& constructor_method() {
    static MethodReference method("<init>", "()V");
    return method;
}

IntegerFieldReference& print_stream_mode_field() {
    static IntegerFieldReference field("m_nMode", "I");
    return field;
}

ClassName& print_stream_class_name() {
    static ClassName name(ClassNameText{.text = "nlvm/lang/PrintStream", .length = 21});
    return name;
}

ClassName& double_class_name() {
    static ClassName name(ClassNameText{.text = "nlvm/lang/Double", .length = 16});
    return name;
}

DoubleFieldReference& double_value_field() {
    static DoubleFieldReference field("m_fVal", "D");
    return field;
}

ClassName& float_class_name() {
    static ClassName name(ClassNameText{.text = "nlvm/lang/Float", .length = 15});
    return name;
}

FloatFieldReference& float_value_field() {
    static FloatFieldReference field("m_fVal", "F");
    return field;
}

ClassName& matrix4x4f_class_name() {
    static ClassName name(ClassNameText{.text = "nlvm/math3d/Matrix4x4f", .length = 22});
    return name;
}

ObjectFieldReference& matrix4x4f_elements_field() {
    static ObjectFieldReference field("m_aElems", "[F");
    return field;
}

ClassName& vector3f_class_name() {
    static ClassName name(ClassNameText{.text = "nlvm/math3d/Vector3f", .length = 20});
    return name;
}

FloatFieldReference& vector3f_x_field() {
    static FloatFieldReference field("x", "F");
    return field;
}

FloatFieldReference& vector3f_y_field() {
    static FloatFieldReference field("y", "F");
    return field;
}

FloatFieldReference& vector3f_z_field() {
    static FloatFieldReference field("z", "F");
    return field;
}

ClassName& vector4f_class_name() {
    static ClassName name(ClassNameText{.text = "nlvm/math3d/Vector4f", .length = 20});
    return name;
}

FloatFieldReference& vector4f_x_field() {
    static FloatFieldReference field("x", "F");
    return field;
}

FloatFieldReference& vector4f_y_field() {
    static FloatFieldReference field("y", "F");
    return field;
}

FloatFieldReference& vector4f_z_field() {
    static FloatFieldReference field("z", "F");
    return field;
}

FloatFieldReference& vector4f_w_field() {
    static FloatFieldReference field("w", "F");
    return field;
}

}

namespace engine::nlvm::native::nlvm_::lang {
void Double::resolve_fields(VirtualMachine* machine) {
    value = machine->find_double_field(&double_class_name(), &double_value_field());
}

void Float::resolve_fields(VirtualMachine* machine) {
    value = machine->find_float_field(&float_class_name(), &float_value_field());
}

void PrintStreamNatives::resolve_fields(VirtualMachine* machine) {
    mode = machine->find_integer_field(&print_stream_class_name(), &print_stream_mode_field());
}
}

namespace engine::nlvm::native::nlvm_::math3d {
namespace {
constexpr std::int32_t mandatory_class = 1;
}

void Matrix4x4fFields::resolve(VirtualMachine* machine) {
    owner_class = machine->find_class(nullptr, &matrix4x4f_class_name(), mandatory_class);
    constructor = owner_class->find_method(&constructor_method());
    elements = machine->find_object_field(&matrix4x4f_class_name(), &matrix4x4f_elements_field());
}

void Vector3fFields::resolve(VirtualMachine* machine) {
    owner_class = machine->find_class(nullptr, &vector3f_class_name(), mandatory_class);
    constructor = owner_class->find_method(&constructor_method());
    x = machine->find_float_field(&vector3f_class_name(), &vector3f_x_field());
    y = machine->find_float_field(&vector3f_class_name(), &vector3f_y_field());
    z = machine->find_float_field(&vector3f_class_name(), &vector3f_z_field());
    ASSERT(y.word == x.word + 1);
    ASSERT(z.word == y.word + 1);
}

void Vector4fFields::resolve(VirtualMachine* machine) {
    owner_class = machine->find_class(nullptr, &vector4f_class_name(), mandatory_class);
    constructor = owner_class->find_method(&constructor_method());
    x = machine->find_float_field(&vector4f_class_name(), &vector4f_x_field());
    y = machine->find_float_field(&vector4f_class_name(), &vector4f_y_field());
    z = machine->find_float_field(&vector4f_class_name(), &vector4f_z_field());
    w = machine->find_float_field(&vector4f_class_name(), &vector4f_w_field());
    ASSERT(y.word == x.word + 1);
    ASSERT(z.word == y.word + 1);
    ASSERT(w.word == z.word + 1);
}

}
