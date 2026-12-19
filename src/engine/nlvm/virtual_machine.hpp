#pragma once

#include "engine/file_path.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"
#include "engine/nlvm/vm_array_class.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/state_predicate.hpp"
#include "engine/nlvm/object_lock.hpp"
#include "engine/nlvm/class_name_equal.hpp"
#include "engine/nlvm/class_name_hash.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine {

struct JobState;

}

namespace engine::nlvm {

struct VMClass;

struct NativeObjectEntry {
    std::uint32_t type = 0;
    IntrusivePointer<RefObject> object;
};

struct NativeObjectEntryList {
    std::vector<NativeObjectEntry> entries;

    NativeObjectEntryList() = default;
    NativeObjectEntryList(NativeObjectEntryList&& other) noexcept = default;
    NativeObjectEntryList(NativeObjectEntryList const&) = delete;
    NativeObjectEntryList& operator=(NativeObjectEntryList const&) = delete;
    ~NativeObjectEntryList();
};

using NativeObjectMap = std::unordered_map<std::uint32_t, NativeObjectEntryList>;

struct VMState;
struct VirtualMachine;
struct Compiler;
struct VMRuntimeException;

struct ClassName;
struct FieldRecord;
struct NativeField;
struct ClassFileCache;

using ClassTable = std::unordered_map<std::string, std::unique_ptr<VMClass>, ClassNameHash, ClassNameEqual>;

struct VirtualMachineEnvironment;

struct VirtualMachine : RefObject {
    VirtualMachine(std::unique_ptr<VirtualMachineEnvironment> bound_environment, FilePath const& class_root, FilePath const& base_path,
                   bool collects_garbage, bool sources_in_latin1);
    ~VirtualMachine() override;

    std::uint64_t consumed_ticks_default_mode = 0;
    std::uint64_t consumed_ticks_third_mode = 0;
    std::uint64_t consumed_ticks_second_mode = 0;
    std::uint64_t consumed_ticks_first_mode = 0;
    std::uint64_t consumed_ticks_total = 0;
    std::vector<IntrusivePointer<VMState>> states;
    std::vector<VMState*> removed_states;
    std::vector<IntrusivePointer<VMState>> added_states;
    FilePath class_root;
    FilePath resource_base_path;
    std::unique_ptr<Compiler> compiler_context;
    std::uint32_t allocation_count = 0;
    std::uint32_t last_collection_time = 0;
    std::unique_ptr<VirtualMachineEnvironment> environment;
    std::uint64_t random_seed = 0;
    ClassTable classes;
    VMClass* string_class = nullptr;
    FieldRecord const* string_characters_field = nullptr;
    std::uint32_t string_characters_word = 0xffffffffu;
    std::vector<std::uint32_t*> objects;
    std::vector<std::uint32_t> free_handles;
    std::vector<std::uint32_t> protected_handles;
    std::vector<std::uint32_t> reserved_handles;
    std::array<std::unique_ptr<VMClass>, 12> primitive_array_classes;
    std::unordered_map<VMClass const*, std::unique_ptr<VMArrayClass>> array_classes;
    std::unique_ptr<std::uint32_t[]> heap;
    std::size_t heap_capacity = 0;
    std::size_t heap_used = 0;
    std::unique_ptr<std::uint32_t[]> second_heap;
    std::size_t second_heap_capacity = 0;
    std::size_t second_heap_used = 0;
    NativeObjectMap native_objects;
    std::vector<std::unique_ptr<std::uint32_t[]>> permanent_objects;
    Mutex run_mutex;
    std::uint64_t object_lock_count = 0;
    bool in_run_states = false;
    bool in_run_state = false;
    std::uint8_t collects_garbage_automatically = 0;
    bool latin1_sources = false;
    std::int32_t third_mode_count = 0;
    std::int32_t second_mode_count = 0;
    std::int32_t first_mode_count = 0;

    void constructed_after_mutex();
    void reset();
    IntrusivePointer<VMState> create_state(JobState* job, std::array<bool, 3> const* compiler_flags, char const* class_name,
                                       FilePath const& park_path);
    std::int32_t random_bits(std::int32_t bits);
    VMClass* find_class(VMState* state, ClassName const* name, std::int32_t mandatory);
    VMClass* find_class_by_name(std::string const& class_name) const;
    VMClass* primitive_array_class(VMState* state, PrimitiveArrayElementType type);
    VMClass* find_array_class(VMState* state, VMClass* component_class, std::int32_t dimensions);
    void resolve_string_class();
    RefObject* find_native_object(std::uint32_t const* type, std::uint32_t handle) const;
    void set_native_object(std::uint32_t const* type, std::uint32_t handle, RefObject* object);
    void unprotect_ref(std::uint32_t handle);
    void protect_ref(std::uint32_t handle);
    void unlock_objects();
    void collect_garbage(std::size_t required_words);
    void collect_garbage_if_pending();
    bool collect_garbage_if_due(bool unused);
    void link_and_install();
    void remove_state(VMState* state);
    void flush_pending_states();
    bool run_state(VMState* state);
    bool run_states(StatePredicate* predicate);
    void report_exception(VMState* state, VMRuntimeException const& exception);
    bool has_active_state() const;
    bool contains_active_state(VMState const* state) const;
    std::uint32_t allocate(std::uint8_t const* instruction_pointer, VMState* state, std::size_t words, void const* header, bool clear,
                           ObjectLock* lock);
    std::uint32_t allocate_permanent(std::uint8_t const* instruction_pointer, VMState* state, std::size_t words, void const* header, bool clear,
                                     ObjectLock* lock);
    std::uint32_t register_object(std::uint8_t const* instruction_pointer, VMState* state, std::uint32_t* words, ObjectLock* lock);
    NativeField find_integer_field(ClassName const* class_name, FieldReference const* field);
    NativeField find_boolean_field(ClassName const* class_name, FieldReference const* field);
    NativeField find_float_field(ClassName const* class_name, FieldReference const* field);
    NativeField find_object_field(ClassName const* class_name, FieldReference const* field);
    NativeField find_double_field(ClassName const* class_name, FieldReference const* field);
    NativeField find_static_object_field(ClassName const* class_name, FieldReference const* field);
    void start_script();
    NativeField find_field_of_type(ClassName const* class_name, FieldReference const* field, FieldType type);

private:
    static VMClass const* class_of_object_words(std::uint32_t const* object);
    static std::unique_ptr<std::uint32_t[]> allocate_second_space(std::size_t words);
};

std::atomic<std::uint64_t>& garbage_collection_microseconds();
std::uint64_t take_garbage_collection_milliseconds();

}
