#pragma once

#include "engine/file_path.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/class_name.hpp"
#include "engine/nlvm/method_reference.hpp"
#include "engine/nlvm/object_lock.hpp"
#include "engine/nlvm/protected_reference.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_memory.hpp"
#include "engine/string_w.hpp"
#include "engine/v_string_w.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <typeinfo>
#include <utility>
#include <vector>

namespace engine {
struct VStringW;
}

namespace engine::nlvm {
struct ClassName;

struct VMClass;

struct RuntimeMethod;

struct VMState;

struct StackTraceEntry;

struct VMNativeFullRunMethod;

struct VMNativeStackRunMethod;

using MethodInvoker = void (*)(VMState* state, RuntimeMethod const* method);

using NativeFunction = void (*)(VMState* state);

struct RuntimeMethod {
    RuntimeConstant const* constant_pool = nullptr;
    MethodInvoker invoke = nullptr;
    void const* native_data = nullptr;
    NativeFunction native_function = nullptr;
    VMNativeStackRunMethod* stack_run_method = nullptr;
    VMNativeFullRunMethod* full_run_method = nullptr;
    std::uint32_t field_word = 0;
    std::uint32_t flags = 0;
    std::uint32_t local_words = 0;
    std::uint32_t non_argument_local_words = 0;
    std::uint32_t maximum_stack_words = 0;
    std::uint32_t frame_words = 0;
    std::uint32_t virtual_index = 0;
    std::uint8_t* code = nullptr;
    std::uint8_t const* code_end = nullptr;
    alignas(16) std::array<std::uint8_t, 0x10> inline_code;
    VMClass const* owner = nullptr;
    MethodReference reference;
    std::vector<std::int32_t> line_table;

    RuntimeMethod(VMClass const* owning_class, char const* method_name, char const* method_signature, std::uint32_t method_flags,
                  std::vector<std::int32_t> const* lines);
    RuntimeMethod(RuntimeMethod const&) = delete;
    RuntimeMethod& operator=(RuntimeMethod const&) = delete;
    ~RuntimeMethod();
    std::int32_t line_at(std::uint32_t code_offset) const;
    std::uint8_t* allocate_code(std::uint32_t size);
    void set_maximum_local_words(std::uint32_t words);
    std::uint32_t code_size() const;
    bool signature_is(char const* signature) const;
    bool is_field_getter_code(std::uint8_t return_opcode_value) const;

    template <typename Native>
    Native const& native_object() const {
        return *static_cast<Native const*>(native_data);
    }
};

struct NativeMethodObject : RefObject {
    virtual void resolve_fields(VirtualMachine* machine);

    bool installed = false;
    std::uint8_t used = 0;
};

struct InterpreterCursor {
    std::uint8_t const* instruction = nullptr;
    std::uint32_t* top = nullptr;
};

struct CallFrame {
    RuntimeMethod const* method = nullptr;
    std::uint8_t const* instruction_pointer = nullptr;
    std::uint32_t frame_offset = 0;
};

struct NativeField {
    VMClass* owner = nullptr;
    std::int32_t word = 0;

    void initialize() {
        owner = nullptr;
        word = -1;
    }
};

using CachedObjectKey = std::pair<std::uint32_t, void const*>;

enum class StackSlotType {
    value,
    reference,
};

struct TypedSlot {
    StackSlotType type = StackSlotType::value;
    std::uint32_t value = 0;
};

struct ResourceName : StringW {
    explicit ResourceName(std::string const& text);
    ResourceName(ResourceName const& other);
};

struct ResourceNameLess {
    using is_transparent = void;

    bool operator()(VStringW const& left, VStringW const& right) const;
};

using ResourceTable = std::map<ResourceName, FilePath, ResourceNameLess>;

enum class CallMode {
    none,
    static_call,
    cached_call,
    cached_instance_call,
};

struct VMState : RefObject {
    explicit VMState(VirtualMachine* machine);
    ~VMState() override;

    std::uint8_t const* instruction_pointer = nullptr;
    std::uint32_t* stack_top = nullptr;
    std::uint32_t* frame = nullptr;
    StackSlotType* type_frame = nullptr;
    RuntimeMethod const* method = nullptr;
    RuntimeConstant const* constant_pool = nullptr;
    std::uint32_t* stack_base = nullptr;
    StackSlotType* type_stack_base = nullptr;
    std::uint64_t stack_capacity = 0;
    std::vector<CallFrame> frames;
    std::uint32_t** objects = nullptr;
    std::uint32_t** objects_end = nullptr;
    VirtualMachine* virtual_machine = nullptr;
    std::uint32_t interpreter_depth = 0;
    std::uint8_t const* yield_instruction_pointer = nullptr;
    ResourceTable resources;
    std::unique_ptr<VMClass> synthetic_class;
    RuntimeMethod* synthetic_method = nullptr;
    RuntimeMethod const* native_method = nullptr;
    std::uint8_t const* native_stack_limit = nullptr;
    bool allows_garbage_collection = false;
    bool active = false;
    bool yielded = false;
    std::uint8_t first_mode_blocked = 0;
    std::uint8_t second_mode_blocked = 0;
    CallMode call_mode = CallMode::none;
    bool call_instance_cached = false;
    ClassName cached_class_name;
    MethodReference cached_method;
    std::uint32_t cached_instance_handle = 0;
    std::int32_t owner_index = -1;
    ClassName instance_class_name;
    std::array<std::int32_t, 2> yield_parameters = {};
    std::map<std::uint32_t, IntrusivePointer<RefObject>> native_objects;
    std::map<CachedObjectKey, IntrusivePointer<RefObject>> cached_objects;
    std::vector<std::uint32_t> stack_words;
    std::vector<StackSlotType> type_words;

    void set_second_mode_blocked(bool blocked);
    void add_resource(std::string const& name, FilePath const& path);
    void reset();
    void start_call(RuntimeMethod const* started);
    void begin_call(ClassName const* class_name, MethodReference const* method);
    void begin_call(MethodReference const* method);
    void begin_call(ProtectedReference const& instance, ClassName const* class_name, MethodReference const* method, bool cache_call);
    void set_virtual_machine(VirtualMachine* machine);
    void collect_stack_trace(std::vector<StackTraceEntry>* trace, std::uint8_t const* instruction_pointer) const;
    void native_set_native_object(std::uint32_t const* type, RefObject* object);
    IntrusivePointer<RefObject> native_get_native_object(std::uint32_t const* type) const;
    void set_first_mode_blocked(bool blocked);
    bool native_declaring_class_name(std::uint32_t handle, MethodReference const* reference, std::string* name) const;
    void native_discard_reference();
    std::int32_t native_pop_int();
    float native_pop_float();
    double native_pop_double();
    std::int64_t native_pop_long();
    std::uint32_t native_pop_reference();
    ProtectedReference native_pop_protected_reference();
    ProtectedReference native_get_reference_argument(std::uint32_t index) const;
    ProtectedReference native_get_this_reference() const;
    ProtectedReference native_get_reference_field(ProtectedReference const& object, NativeField const* field) const;
    ProtectedReference protected_reference(std::uint32_t handle) const;
    void native_push_reference(ProtectedReference const& reference);
    void native_push_float(float value);
    void native_push_int(std::int32_t value);
    void native_push_double(double value);
    void native_push_long(std::int64_t value);
    VMClass* native_class(std::uint32_t handle) const;
    std::int32_t native_get_int_argument(std::uint32_t index) const;
    bool native_get_bool_argument(std::uint32_t index) const;
    float native_get_float_argument(std::uint32_t index) const;
    double native_get_double_argument(std::uint32_t index) const;
    std::int64_t native_get_long_argument(std::uint32_t index) const;
    RefObject* native_find_native_object(std::uint32_t const* type, std::uint32_t handle) const;
    IntrusivePointer<RefObject> native_acquire_native_object(std::uint32_t const* type, std::uint32_t handle) const;
    void native_attach_native_object(std::uint32_t const* type, std::uint32_t handle, RefObject* object);

    float native_get_float_field(std::uint32_t handle, NativeField const* field) const;
    void native_get_int_fields(std::uint32_t handle, std::int32_t count, NativeField const* fields, std::int32_t* values) const;
    void native_set_float_fields(std::uint32_t handle, std::int32_t count, NativeField const* fields, float const* values);
    void native_set_int_field(std::uint32_t handle, NativeField const* field, std::int32_t value);
    std::int32_t native_get_int_field(std::uint32_t handle, NativeField const* field) const;
    void native_set_bool_field(std::uint32_t handle, NativeField const* field, std::int32_t value);
    void native_set_reference_field(std::uint32_t handle, NativeField const* field, std::uint32_t value);
    double native_get_double_field(std::uint32_t handle, NativeField const* field) const;
    void native_set_double_field(std::uint32_t handle, NativeField const* field, double value);
    std::uint32_t const* native_array_words(std::uint32_t handle) const;

    void native_return_int(std::int32_t value);
    void native_return_reference(ProtectedReference const& reference);
    void native_return_null();
    void native_return_void();
    std::uint32_t* leave_native_frame();
    void clear_frame_types(std::ptrdiff_t words);
    void restore_caller_frame();
    std::uint32_t* return_word(std::uint32_t* top);
    std::uint32_t* return_wide(std::uint32_t* top);
    std::uint32_t* return_int(std::uint32_t* top);
    std::uint32_t* return_float(std::uint32_t* top);
    std::uint32_t* return_long(std::uint32_t* top);
    std::uint32_t* return_double(std::uint32_t* top);
    std::uint32_t* return_reference(std::uint32_t* top);
    std::uint32_t* return_void(std::uint32_t* top);
    std::uint8_t const* lookup_switch_target(std::uint8_t const* instruction, std::int32_t key) const;
    std::uint32_t* load_wide_array_element(std::uint8_t const* instruction, std::uint32_t* top) const;
    std::uint32_t* store_wide_array_element(std::uint8_t const* instruction, std::uint32_t* top) const;
    std::uint8_t const* execute_wide(std::uint8_t const* instruction, std::uint32_t* top);
    StaticFieldConstant const& static_field_constant(std::uint8_t const* operands) const;
    std::uint8_t const* get_static_field(std::uint8_t* operands, std::uint32_t* top);
    std::uint8_t const* put_static_field(std::uint8_t* operands, std::uint32_t* top);
    RefObject* native_find_cached_object(std::uint32_t entity, void const* type) const;
    void native_cache_object(std::uint32_t entity, void const* type, RefObject* object);
    std::uint32_t* duplicate_top_below_second(std::uint32_t* top);
    std::uint32_t* duplicate_top_below_third(std::uint32_t* top);
    std::uint32_t* duplicate_pair_below_third(std::uint32_t* top);
    std::uint32_t* duplicate_pair_below_fourth(std::uint32_t* top);
    TypedSlot take_typed_slot();
    void place_typed_slot(std::uint32_t* slot, TypedSlot typed);

    StackSlotType* type_slot(std::uint32_t* slot) const;
    std::uint32_t* object_words(std::uint32_t handle) const;
    std::uint32_t* checked_object_words(std::uint32_t handle) const;

    template <typename Value>
    Value object_field(std::uint32_t handle, std::size_t word) const {
        return load_value<Value>(object_words(handle) + word);
    }

    template <typename Value>
    void set_object_field(std::uint32_t handle, std::size_t word, Value const& value) const {
        store_value(object_words(handle) + word, value);
    }

    template <typename Constant>
    Constant const& constant(std::size_t index) const {
        return std::get<Constant>(constant_pool[index]);
    }

    VMClass const* class_of_object(std::uint32_t handle) const;
    void interpret();
    bool interpret_instruction(InterpreterCursor& cursor);
    std::uint8_t const* invoke_interface(std::uint8_t const* operands, std::uint32_t* top);
    std::uint32_t* store_reference_array_element(std::uint8_t const* instruction, std::uint32_t* top);
    std::uint8_t const* check_cast(std::uint8_t const* operands, std::uint32_t* top);
    std::uint8_t const* instanceof(std::uint8_t const* operands, std::uint32_t* top);
    std::uint8_t const* get_field(std::uint8_t* operands);
    std::uint8_t const* put_field(std::uint8_t* operands);
    std::uint8_t const* execute_intrinsic(std::uint8_t const* operands, std::uint32_t* top);
    std::uint8_t const* new_object(std::uint8_t const* operands);
    std::uint32_t allocate_array(std::uint8_t const* resume, VMClass* array_class, std::int32_t length, bool clear, bool permanent);
    std::uint32_t allocate_reference_array(std::uint8_t const* resume, VMClass* component_class, std::int32_t length);
    void push_new_reference(std::uint32_t handle);
    std::uint32_t create_char_array(std::uint8_t const* resume, wchar_t const* characters, std::int32_t length, bool permanent);
    std::uint32_t create_string(std::uint8_t const* resume, wchar_t const* characters, std::int32_t length, bool permanent);
    std::uint32_t create_string_from_utf8(std::uint8_t const* resume, std::string const& text);
    std::uint32_t intern_string_constant(std::uint8_t const* resume, VStringW const& text);
    ProtectedReference native_create_string(VStringW const& text);
    ProtectedReference native_create_string_from_utf8(std::string const& text);
    ProtectedReference native_create_char_array(VStringW const& text);
    ProtectedReference native_create_int_array(std::int32_t length, std::int32_t const* values);
    ProtectedReference native_create_byte_array(std::int32_t length, std::uint8_t const* values);
    ProtectedReference native_get_static_reference(NativeField const* field);
    void native_set_static_reference(NativeField const* field, ProtectedReference const& value);
    ProtectedReference native_create_instance(ClassName const* name);
    void native_get_utf8_string(std::uint32_t handle, std::string* text) const;
    void native_get_string(std::uint32_t handle, VStringW* text) const;
    void native_get_char_array_string(std::uint32_t handle, VStringW* text) const;
    void native_get_byte_array(std::uint32_t handle, std::vector<std::uint8_t>* bytes) const;
    ObjectLock native_lock_object(std::uint32_t handle) const;
    std::uint32_t native_get_checked_reference_in_array(ObjectLock const* lock, std::int32_t index);
    float native_get_checked_float_in_array(ObjectLock const* lock, std::int32_t index);
    void native_set_checked_float_in_array(ObjectLock const* lock, std::int32_t index, float value);
    ProtectedReference native_create_object(VMClass* vm_class);
    ProtectedReference native_construct_object(VMClass* vm_class, RuntimeMethod const* constructor);
    void native_invoke_instance_method(VMClass const* declaring_class, RuntimeMethod const* method);
    void native_invoke_virtual_method(MethodReference const* reference);
    ProtectedReference adopted_reference(std::uint32_t handle) const;
    std::uint8_t const* new_primitive_array(std::uint8_t const* operands);
    std::uint8_t const* new_reference_array(std::uint8_t const* operands);
    std::uint8_t const* new_multi_dimensional_array(std::uint8_t const* operands);
    std::uint32_t allocate_multi_dimensional_array(std::uint8_t const* resume, VMClass* array_class, std::int32_t const* dimensions,
                                                   std::int32_t index, std::int32_t count);
    std::uint8_t const* initialize_class_for_static_invoke(std::uint8_t const* resume, VMClass* owner);
    std::uint32_t* grow_stack(std::uint64_t required_words, std::uint32_t* top);
    void push_call_frame(std::uint8_t const* resume, std::uint32_t frame_offset);
    std::uint8_t const* enter_method(RuntimeMethod const* entered);
    void enter_method_with_frame(RuntimeMethod const* entered);
    void native_yield(std::int32_t first_parameter, std::int32_t second_parameter);
    std::uint8_t const* initialize_static_class(std::uint8_t const* resume, std::uint32_t* top, VMClass* owner);
    void initialize_class(VMClass* vm_class);
    [[noreturn]] void throw_null_pointer_exception(std::uint8_t const* instruction_pointer) const;
    [[noreturn]] void throw_array_index_out_of_bounds_exception(std::uint8_t const* instruction_pointer) const;
    [[noreturn]] void throw_invalid_opcode(std::uint8_t const* instruction_pointer) const;
    void start_static_call(MethodReference const* method);
    void start_instance_call(ProtectedReference const& instance, ClassName const* class_name, MethodReference const* method, bool cache_call);
    void start_synthetic_call(ClassName const* class_name, MethodReference const* method);
    std::uint8_t const* run_pending_initializer(std::uint8_t const* resume, VMClass* owner);

private:
    static std::uint8_t* write_byte(std::uint8_t* position, std::uint32_t value);
    static std::uint8_t* write_short(std::uint8_t* position, std::uint32_t value);
    static std::int32_t line_number_at(RuntimeMethod const* method, std::uint8_t const* instruction);
    static void patch_operand(std::uint8_t* operands, std::uint8_t opcode, std::uint32_t word);
};

struct NativeContext {
    VMState* state = nullptr;
};

std::uint32_t* push_float_constant(VMState* state, RuntimeConstant const* constant, std::uint32_t* top);
std::uint32_t* push_int_constant(VMState* state, RuntimeConstant const* constant, std::uint32_t* top);
std::uint32_t* push_string_constant(VMState* state, RuntimeConstant const* constant, std::uint32_t* top);
std::uint32_t* push_two_word_constant(VMState* state, RuntimeConstant const* constant, std::uint32_t* top);

[[noreturn]] void throw_runtime_exception(VMState const* state, std::uint8_t const* instruction_pointer, char const* name);
[[noreturn]] void throw_runtime_exception_at_current_instruction(VMState const* state, char const* name);
[[noreturn]] void throw_illegal_argument_exception(NativeContext const* context, char const* message);
[[noreturn]] void throw_native_error(NativeContext const* context, char const* message);

char const* null_pointer_exception_name();
char const* array_index_out_of_bounds_exception_name();
char const* array_store_exception_name();
char const* index_out_of_bounds_exception_name();
char const* abstract_method_error_name();
char const* incompatible_class_change_error_name();
char const* out_of_memory_error_name();
char const* out_of_memory_in_collection_error_name();

[[noreturn]] void throw_runtime_exception_with_text(VMState const* state, std::uint8_t const* instruction_pointer, std::string const& text);


char const* opcode_name(std::int32_t opcode, std::string* buffer);
std::uint8_t const* return_to_native_instruction();

void invoke_bytecode_method(VMState* state, RuntimeMethod const* method);
void invoke_native_full_run_method(VMState* state, RuntimeMethod const* method);
void invoke_native_run_function(VMState* state, RuntimeMethod const* method);
void invoke_native_full_run_method_in_frame(VMState* state, RuntimeMethod const* method);
void invoke_native_run_function_in_frame(VMState* state, RuntimeMethod const* method);
void trivial_receiver_method(VMState* state, RuntimeMethod const* method);
void trivial_receiver_and_argument_method(VMState* state, RuntimeMethod const* method);
void trivial_true_method(VMState* state, RuntimeMethod const* method);
void trivial_false_method(VMState* state, RuntimeMethod const* method);
void trivial_word_getter(VMState* state, RuntimeMethod const* method);
void trivial_reference_getter(VMState* state, RuntimeMethod const* method);

std::int32_t double_to_int(double value);
std::int32_t float_to_int(float value);
std::int64_t double_to_long(double value);
std::int64_t float_to_long(float value);
std::int64_t shift_right_long(std::int64_t value, std::int64_t shift);

inline std::int32_t divided(std::int32_t dividend, std::int32_t divisor) {
    if (divisor == -1) {
        return static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(dividend));
    }
    return dividend / divisor;
}

inline std::int32_t division_remainder(std::int32_t dividend, std::int32_t divisor) {
    if (divisor == -1) {
        return 0;
    }
    return dividend % divisor;
}

inline std::int64_t divided(std::int64_t dividend, std::int64_t divisor) {
    if (divisor == -1) {
        return static_cast<std::int64_t>(0ull - static_cast<std::uint64_t>(dividend));
    }
    return dividend / divisor;
}

inline std::int64_t division_remainder(std::int64_t dividend, std::int64_t divisor) {
    if (divisor == -1) {
        return 0;
    }
    return dividend % divisor;
}

inline void require_reference(VMState* state, std::uint32_t handle) {
    if (handle == 0) {
        state->throw_null_pointer_exception(state->instruction_pointer);
    }
}
}
