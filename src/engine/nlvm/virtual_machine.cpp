#include "engine/nlvm/virtual_machine.hpp"

#include "engine/allege.hpp"
#include "engine/console_front_end.hpp"
#include "engine/engine_option.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex.hpp"
#include "engine/nlvm/class_file.hpp"
#include "engine/nlvm/class_file_cache.hpp"
#include "engine/nlvm/class_name.hpp"
#include "engine/nlvm/class_name_equal.hpp"
#include "engine/nlvm/class_name_hash.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/native_field_resolution.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/object_lock.hpp"
#include "engine/nlvm/state_predicate.hpp"
#include "engine/nlvm/virtual_machine_environment.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_exception.hpp"
#include "engine/nlvm/vm_memory.hpp"
#include "engine/nlvm/vm_native_method.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::nlvm {
namespace {
constexpr std::uint64_t random_mask = 0xffffffffffff;

}

std::int32_t VirtualMachine::random_bits(std::int32_t bits) {
    random_seed = (random_seed * 0x5deece66d + 0xb) & random_mask;
    return static_cast<std::int32_t>(random_seed >> static_cast<std::uint32_t>(48 - bits));
}

RefObject* VirtualMachine::find_native_object(std::uint32_t const* type, std::uint32_t handle) const {
    auto const found = native_objects.find(handle);
    if (found == native_objects.end()) {
        return nullptr;
    }
    auto const& entries = found->second.entries;
    auto const wanted = *type;
    auto const entry = std::ranges::lower_bound(entries, wanted, {}, &NativeObjectEntry::type);
    if (entry == entries.end() || wanted < entry->type) {
        return nullptr;
    }
    return entry->object.get();
}

void VirtualMachine::set_native_object(std::uint32_t const* type, std::uint32_t handle, RefObject* object) {
    auto& entries = native_objects[handle].entries;
    auto const position = std::ranges::lower_bound(entries, *type, {}, &NativeObjectEntry::type);
    if (position == entries.end() || position->type != *type) {
        entries.insert(position, {.type = *type, .object = IntrusivePointer<RefObject>::retained(object)});
        return;
    }
    if (position->object.get() != object) {
        position->object = IntrusivePointer<RefObject>::retained(object);
    }
}

void VirtualMachine::unprotect_ref(std::uint32_t handle) {
    if (handle == 0) {
        return;
    }
    for (auto position = protected_handles.size(); position != 0;) {
        --position;
        if (protected_handles[position] == handle) {
            protected_handles[position] = protected_handles.back();
            protected_handles.pop_back();
            return;
        }
    }
    Tools::intern_error("unprotectRef: handle not protected");
}

void VirtualMachine::protect_ref(std::uint32_t handle) {
    if (handle == 0) {
        return;
    }
    protected_handles.push_back(handle);
}

namespace {
constexpr std::int32_t mandatory_class = 1;

constexpr std::int32_t MANDATORY_FIELD = 1;
}

NativeField VirtualMachine::find_field_of_type(ClassName const* class_name, FieldReference const* field, FieldType type) {
    auto* const vm_class = find_class(nullptr, class_name, mandatory_class);
    auto const* const record = vm_class->find_field(nullptr, field, MANDATORY_FIELD);
    if (record->type != type) {
        engine::throw_runtime_exception("InternalError: native_findFieldWordOffset: invalid type");
    }
    return {.owner = vm_class, .word = static_cast<std::int32_t>(record->word)};
}

NativeField VirtualMachine::find_integer_field(ClassName const* class_name, FieldReference const* field) {
    return find_field_of_type(class_name, field, FieldType::integer);
}

NativeField VirtualMachine::find_boolean_field(ClassName const* class_name, FieldReference const* field) {
    return find_field_of_type(class_name, field, FieldType::integer);
}

NativeField VirtualMachine::find_float_field(ClassName const* class_name, FieldReference const* field) {
    return find_field_of_type(class_name, field, FieldType::float_value);
}

NativeField VirtualMachine::find_object_field(ClassName const* class_name, FieldReference const* field) {
    return find_field_of_type(class_name, field, FieldType::reference);
}

NativeField VirtualMachine::find_double_field(ClassName const* class_name, FieldReference const* field) {
    return find_field_of_type(class_name, field, FieldType::double_value);
}

NativeField VirtualMachine::find_static_object_field(ClassName const* class_name, FieldReference const* field) {
    auto* const vm_class = find_class(nullptr, class_name, mandatory_class);
    auto const* const record = vm_class->find_static_field(nullptr, field, MANDATORY_FIELD);
    if (record->type != FieldType::reference) {
        engine::throw_runtime_exception("InternalError: native_findStaticFieldWordOffset: invalid type");
    }
    return {.owner = vm_class, .word = static_cast<std::int32_t>(record->word)};
}

VirtualMachine::VirtualMachine(std::unique_ptr<VirtualMachineEnvironment> bound_environment, FilePath const& root, FilePath const& base,
                               bool collects_garbage, bool sources_in_latin1)
    : class_root(root), resource_base_path(base), environment(std::move(bound_environment)) {
    collects_garbage_automatically = collects_garbage;
    latin1_sources = sources_in_latin1;
    constructed_after_mutex();
}

void VirtualMachine::constructed_after_mutex() {
    if (environment->virtual_machine != nullptr) {
        Tools::intern_error("binding multiple VMs to VME");
    }
    environment->virtual_machine = this;
    classes.max_load_factor(0.7f);
    native_objects.max_load_factor(0.9f);
    resource_base_path.text.shrink_to_fit();
    class_root.text.shrink_to_fit();
    in_run_states = false;
    in_run_state = false;
    object_lock_count = 0;
    consumed_ticks_default_mode = 0;
    consumed_ticks_third_mode = 0;
    consumed_ticks_second_mode = 0;
    consumed_ticks_first_mode = 0;
    consumed_ticks_total = 0;
    heap_capacity = 0;
    heap_used = 0;
    second_heap_capacity = 0;
    second_heap_used = 0;
    reset();
}

void VirtualMachine::reset() {
    if (engine_option(EngineOption::timedemo)) {
        random_seed = 0;
    } else {
        random_seed = static_cast<std::uint64_t>(static_cast<std::int64_t>(random_integer(0, std::numeric_limits<std::int32_t>::max())));
    }
    for (auto& [name, vm_class] : classes) {
        vm_class.reset();
    }
    classes.clear();
    for (auto& array_class : primitive_array_classes) {
        array_class.reset();
    }
    array_classes.clear();
    heap.reset();
    heap_capacity = 0;
    heap_used = 0;
    second_heap.reset();
    second_heap_capacity = 0;
    second_heap_used = 0;
    native_objects.clear();
    objects.assign(1, nullptr);
    for (auto const& state : states) {
        state->objects = objects.data();
        state->objects_end = objects.data() + objects.size();
    }
    for (auto const& state : added_states) {
        state->objects = objects.data();
        state->objects_end = objects.data() + objects.size();
    }
    for (auto* state : removed_states) {
        state->objects = objects.data();
        state->objects_end = objects.data() + objects.size();
    }
    free_handles.clear();
    protected_handles.clear();
    reserved_handles.clear();
    permanent_objects.clear();
    object_lock_count = 0;
    allocation_count = 0;
    last_collection_time = static_cast<std::uint32_t>(System::milliseconds());
    string_class = nullptr;
    string_characters_field = nullptr;
    consumed_ticks_default_mode = 0;
    consumed_ticks_third_mode = 0;
    consumed_ticks_second_mode = 0;
    consumed_ticks_first_mode = 0;
    consumed_ticks_total = 0;
    string_characters_word = 0xffffffffu;
}

IntrusivePointer<VMState> VirtualMachine::create_state(JobState* job, std::array<bool, 3> const* compiler_flags, char const* class_name,
                                                   FilePath const& park_path) {
    IntrusivePointer<VMState> result;
    std::string class_path_name(class_name);
    dots_to_slashes(class_path_name);
    std::vector<ClassSourcePath> roots;
    if (!resource_base_path.text.empty()) {
        if (resource_base_path.text[0] == '/' || resource_base_path.protocol_separator() != -1) {
            roots.push_back({.path = resource_base_path, .is_class_root = false});
        } else {
            auto& entry = roots.emplace_back();
            entry.is_class_root = false;
            entry.path.assign(application_directory());
            entry.path.append_path(resource_base_path);
        }
    }
    roots.push_back({.path = class_root, .is_class_root = true});
    if (compiler_context != nullptr) {
        compiler_context->clear_messages();
    } else {
        compiler_context = std::make_unique<Compiler>(&roots, latin1_sources);
    }
    auto* const compiler = compiler_context.get();
    compiler->suppress_warnings = (*compiler_flags)[0];
    compiler->second_flag = (*compiler_flags)[1];
    compiler->report_resource_hints = (*compiler_flags)[2];
    auto const source_name = class_path_name + ".nlvm";
    std::vector<IntrusivePointer<ClassFile>> generated;
    auto* const cache = environment->class_file_cache.get();
    if (cache == nullptr) {
        Tools::intern_error("no class cache");
    }
    compiler->compile_class(source_name, cache, &generated);
    for (auto& generated_file : generated) {
        auto* const file = generated_file.get();
        if (classes.contains(file->name)) {
            continue;
        }
        auto created = file->create_vm_class();
        if (created != nullptr) {
            classes.emplace(file->name, std::move(created));
        }
    }
    compiler->report_messages(*job, park_path);
    if (compiler->has_errors()) {
        return result;
    }
    for (auto const& [name, vm_class] : classes) {
        if (vm_class->system_class) {
            continue;
        }
        if (starts_with(vm_class->name.c_str(), "nlvm/lang/")) {
            job->add_error("Error: replacement of internal class found, cannot initialize virtual machine!\n");
            return result;
        }
    }
    auto* const state = new VMState(this);
    result = IntrusivePointer<VMState>{state};
    state->instance_class_name.assign(ClassName(class_path_name, false));
    if (in_run_states || in_run_state) {
        added_states.push_back(result);
    } else {
        states.push_back(result);
    }
    return result;
}

void VirtualMachine::start_script() {
    compiler_context.reset();
}

VirtualMachine::~VirtualMachine() {
    auto* const bound = environment.get();
    if (bound->virtual_machine != this) {
        Tools::intern_error("unbinding unknown VM from VME");
    }
    for (auto* installer = bound->first.get(); installer != nullptr; installer = installer->next.get()) {
        installer->installed = false;
    }
    for (auto& registration : bound->call_flags) {
        registration->installed = false;
    }
    bound->virtual_machine = nullptr;
    environment.reset();
    reset();
    for (auto& state : states) {
        state->set_virtual_machine(nullptr);
        state.reset();
    }
    states.clear();
    compiler_context.reset();
}

namespace {
template <typename Entries>
auto find_state(Entries const& states, VMState const* state) {
    return std::ranges::find_if(states, [state](auto const& entry) { return std::to_address(entry) == state; });
}
}

bool VirtualMachine::has_active_state() const {
    for (auto const& state : states) {
        if (state->active) {
            return true;
        }
    }
    return false;
}

bool VirtualMachine::contains_active_state(VMState const* state) const {
    if (find_state(states, state) == states.end()) {
        return false;
    }
    return state->active;
}

void VirtualMachine::remove_state(VMState* state) {
    if (!in_run_states && !in_run_state) {
        auto const position = find_state(states, state);
        if (position == states.end()) {
            Tools::intern_error("invalid vmstate");
        }
        state->set_virtual_machine(nullptr);
        states.erase(position);
        return;
    }
    if (find_state(added_states, state) == added_states.end()) {
        removed_states.push_back(state);
        return;
    }
    auto next_index = added_states.size();
    while (added_states[next_index - 1].get() != state) {
        --next_index;
        if (next_index == 0) {
            Tools::intern_error("invalid vmstate");
        }
    }
    state->set_virtual_machine(nullptr);
    added_states.erase(added_states.begin() + static_cast<std::ptrdiff_t>(next_index - 1));
}

void VirtualMachine::flush_pending_states() {
    for (auto* const state : removed_states) {
        auto const position = find_state(states, state);
        if (position == states.end()) {
            Tools::intern_error("invalid vmstate");
        }
        state->set_virtual_machine(nullptr);
        states.erase(position);
    }
    removed_states.clear();
    for (auto& state : added_states) {
        states.push_back(std::move(state));
    }
    added_states.clear();
}

bool VirtualMachine::run_state(VMState* state) {
    ASSERT(!in_run_state);
    ASSERT(state->virtual_machine == this);
    auto finished = [&](bool result) {
        if (!in_run_states) {
            flush_pending_states();
        }
        return result;
    };
    auto const removed = find_state(removed_states, state) != removed_states.end();
    if (!state->active || removed) {
        return finished(false);
    }
    in_run_state = true;
    if (state->yielded) {
        in_run_state = false;
        return finished(true);
    }
    std::uint64_t stack_size = 0;
    std::uint64_t stack_base = 0;
    auto const bounded = System::thread_stack_bounds(&stack_base, &stack_size);
    std::uint8_t stack_marker = 0;
    state->native_stack_limit = bounded ? reinterpret_cast<std::uint8_t const*>(stack_base + 0x2800)
                                        : &stack_marker - 0xe1000;
    catching_runtime_exception([&] { state->interpret(); },
                               [&](VMRuntimeException& exception) { report_exception(state, exception); });
    auto const active = state->active;
    in_run_state = false;
    return finished(active);
}

bool VirtualMachine::run_states(StatePredicate* predicate) {
    ASSERT(!in_run_states && !in_run_state);
    in_run_states = true;
    auto any_active = false;
    for (auto const& entry : states) {
        auto* const state = entry.get();
        if (!predicate->accepts(state)) {
            continue;
        }
        if (find_state(removed_states, state) != removed_states.end()) {
            continue;
        }
        any_active = run_state(state) || any_active;
    }
    in_run_states = false;
    auto const has_added = !added_states.empty();
    flush_pending_states();
    return has_added || any_active;
}

void VirtualMachine::link_and_install() {
    for (auto const& [name, vm_class] : classes) {
        vm_class->link_hierarchy(this);
    }
    auto* const installed_environment = environment.get();
    for (auto* installer = installed_environment->first.get(); installer != nullptr; installer = installer->next.get()) {
        if (!installer->linked || installer->installed) {
            continue;
        }
        installer->resolve_fields(this);
        installer->installed = true;
    }
    for (auto& entry : installed_environment->call_flags) {
        auto* const registration = entry.get();
        if (registration->used == 0 || registration->installed) {
            continue;
        }
        registration->resolve_fields(this);
        registration->installed = true;
    }
}

VMClass* VirtualMachine::find_class_by_name(std::string const& class_name) const {
    for (auto const& [key, vm_class] : classes) {
        if (vm_class->name == class_name) {
            return vm_class.get();
        }
    }
    return nullptr;
}

namespace {
constexpr std::size_t MAXIMUM_ARRAY_DIMENSIONS = 0xfe;
}

VMClass* VirtualMachine::find_class(VMState* state, ClassName const* name, std::int32_t mandatory) {
    auto const* const text = name->text;
    if (text[0] == '[') {
        auto const element = static_cast<std::uint32_t>(static_cast<signed char>(text[1])) - 'B';
        if (element <= 0x19) {
            switch (text[1]) {
                case 'B':
                    return primitive_array_class(state, PrimitiveArrayElementType::byte_value);
                case 'C':
                    return primitive_array_class(state, PrimitiveArrayElementType::character);
                case 'D':
                    return primitive_array_class(state, PrimitiveArrayElementType::double_value);
                case 'F':
                    return primitive_array_class(state, PrimitiveArrayElementType::float_value);
                case 'I':
                    return primitive_array_class(state, PrimitiveArrayElementType::integer);
                case 'J':
                    return primitive_array_class(state, PrimitiveArrayElementType::long_value);
                case 'S':
                    return primitive_array_class(state, PrimitiveArrayElementType::short_value);
                case 'Z':
                    return primitive_array_class(state, PrimitiveArrayElementType::boolean_value);
                case 'L': {
                    ClassName const component(text + 2, name->length - 3);
                    auto* const component_class = find_class(state, &component, mandatory);
                    if (component_class == nullptr) {
                        return nullptr;
                    }
                    return find_array_class(state, component_class, mandatory);
                }
                case '[': {
                    std::size_t nested = 0;
                    while (text[1 + nested] == '[') {
                        ++nested;
                    }
                    if (nested > MAXIMUM_ARRAY_DIMENSIONS) {
                        if (mandatory == 0) {
                            return nullptr;
                        }
                        throw_runtime_exception(state, state != nullptr ? state->instruction_pointer : nullptr,
                                                "InternalError: array dimension too large");
                    }
                    ClassName const component(text + 1, name->length - 1);
                    auto* const component_class = find_class(state, &component, mandatory);
                    if (component_class == nullptr) {
                        return nullptr;
                    }
                    return find_array_class(state, component_class, mandatory);
                }
                default:
                    break;
            }
        }
    }
    if (auto const found = classes.find(*name); found != classes.end()) {
        return found->second.get();
    }
    if (mandatory == 0) {
        return nullptr;
    }
    std::string dotted(name->text, name->length);
    std::ranges::replace(dotted, '/', '.');
    std::string message("ClassNotFoundError: ");
    message.append(dotted.data(), dotted.size());
    throw_runtime_exception_with_text(state, state != nullptr ? state->instruction_pointer : nullptr, message);
}

namespace {
constexpr std::uint32_t LAST_CONTINUING_ENTRY_INDEX = 0x62;
}

void VirtualMachine::report_exception(VMState* state, VMRuntimeException const& exception) {
    state->active = false;
    if (exception.is_exit) {
        if (exception.exit_code != 0) {
            log_error("Exit code: %d\n", exception.exit_code);
        }
        return;
    }
    std::string signature;
    console_mutex().lock();
    log_error("\nException: %s\n", exception.what());
    auto const* const entry_begin = exception.stack_trace.data();
    auto const* const end = entry_begin + exception.stack_trace.size();
    auto const* entry = entry_begin;
    std::uint32_t reported = 0;
    while (entry != end) {
        if (entry->method_name.empty()) {
            break;
        }
        signature = method_description(entry->class_name.c_str(), entry->method_name.c_str(), entry->descriptor.c_str(), entry->access_flags);
        if (signature.empty()) {
            break;
        }
        auto const line = entry->line;
        auto show_line = false;
        auto show_file = false;
        if (!entry->without_source_location) {
            show_line = line > 0;
            show_file = !entry->source_file.text.empty();
        }
        std::string text;
        text.append("                at ");
        text.append(signature);
        if (show_file) {
            text.append(" in file ");
            std::string path;
            entry->source_file.get_text(path);
            text.append(path);
        }
        if (show_line) {
            text.append(" in line ");
            text.append(std::to_string(line));
        }
        log_leveled(LogLevel::error, "%s\n", text.c_str());
        if (reported > LAST_CONTINUING_ENTRY_INDEX) {
            break;
        }
        ++reported;
        ++entry;
    }
    console_mutex().unlock();
}

namespace {
constexpr std::uint32_t PENDING_ALLOCATION_THRESHOLD = 1000;

constexpr std::uint32_t DUE_ALLOCATION_SHIFTED_LIMIT = 0xc34;

constexpr std::size_t MINIMUM_SECOND_SPACE_WORDS = 100;

constexpr std::size_t MAXIMUM_SECOND_SPACE_WORDS = 0x400000;
}

VMClass const* VirtualMachine::class_of_object_words(std::uint32_t const* object) {
    return load_value<VMClass const*>(object);
}

std::unique_ptr<std::uint32_t[]> VirtualMachine::allocate_second_space(std::size_t words) {
    try {
        return std::make_unique_for_overwrite<std::uint32_t[]>(words);
    } catch (std::bad_alloc const&) {
        throw_runtime_exception(nullptr, nullptr, out_of_memory_in_collection_error_name());
    }
}

void VirtualMachine::collect_garbage_if_pending() {
    if (allocation_count >= PENDING_ALLOCATION_THRESHOLD) {
        collect_garbage(0);
    }
}

bool VirtualMachine::collect_garbage_if_due(bool) {
    if (allocation_count < PENDING_ALLOCATION_THRESHOLD) {
        return false;
    }
    if ((allocation_count >> 5) <= DUE_ALLOCATION_SHIFTED_LIMIT) {
        auto const elapsed = static_cast<std::uint32_t>(System::milliseconds()) - last_collection_time;
        if (elapsed < 1000) {
            return false;
        }
    }
    collect_garbage(0);
    return true;
}

void VirtualMachine::collect_garbage(std::size_t required_words) {
    auto const started = System::profiling_clock_nanoseconds();
    if (object_lock_count != 0) {
        throw_runtime_exception(nullptr, nullptr, "InternalError: GC -> trying to run garbage collector while there are active object locks");
    }
    if (heap_used != 0) {
        auto const needed = required_words == 0 ? heap_used : required_words;
        auto words = needed > MINIMUM_SECOND_SPACE_WORDS ? needed : MINIMUM_SECOND_SPACE_WORDS;
        if (words < (second_heap_capacity >> 1)) {
            second_heap.reset();
            second_heap_capacity = 0;
            second_heap = allocate_second_space(words);
            second_heap_capacity = words;
        } else if (words > second_heap_capacity) {
            auto const doubled = second_heap_capacity * 2;
            auto const grown = doubled > words ? doubled : words;
            words = grown < MAXIMUM_SECOND_SPACE_WORDS ? grown : MAXIMUM_SECOND_SPACE_WORDS;
            if (second_heap != nullptr) {
                second_heap.reset();
                second_heap_capacity = 0;
            }
            second_heap = allocate_second_space(words);
            second_heap_capacity = words;
        }
        if (second_heap_capacity < heap_used) {
            throw_runtime_exception(nullptr, nullptr, "InternalError: GC -> 2nd space too small");
        }
        auto const in_heap = [&](std::uint32_t const* pointer) {
            std::uint32_t const* const begin = heap.get();
            return !std::less<>{}(pointer, begin) && std::less<>{}(pointer, begin + heap_capacity);
        };
        auto const forward = [&](std::uint32_t handle) {
            auto* const object = objects[handle];
            if (!in_heap(object)) {
                return;
            }
            auto* const destination = second_heap.get() + second_heap_used;
            auto const copied_words = class_of_object_words(object)->object_words(object);
            std::memcpy(destination, object, std::size_t{copied_words} * sizeof(std::uint32_t));
            second_heap_used += copied_words;
            objects[handle] = destination;
        };
        for (auto const& state : states) {
            auto count = state->stack_top - state->stack_base + 1;
            if (count == 0) {
                continue;
            }
            auto const* stack = state->stack_base;
            auto const* types = state->type_stack_base;
            do {
                if (*types == StackSlotType::reference && *stack != 0) {
                    forward(*stack);
                }
                ++stack;
                ++types;
                --count;
            } while (count != 0);
        }
        for (auto const& [name, vm_class] : classes) {
            if (!vm_class->static_initialized) {
                continue;
            }
            for (auto const reference_word : vm_class->static_reference_words) {
                auto const handle = vm_class->static_words[reference_word];
                if (handle != 0) {
                    forward(handle);
                }
            }
        }
        for (auto const protected_handle : protected_handles) {
            forward(protected_handle);
        }
        if (second_heap_used != 0) {
            std::size_t scanned = 0;
            do {
                auto const* const object = second_heap.get() + scanned;
                auto const* const object_class = class_of_object_words(object);
                auto const reference_count = object_class->reference_count(object);
                if (reference_count != 0) {
                    std::uint64_t reference = 0;
                    do {
                        auto const handle = object_class->reference_at(object, reference);
                        if (handle != 0) {
                            forward(handle);
                        }
                        ++reference;
                    } while (reference != reference_count);
                }
                scanned += object_class->object_words(object);
            } while (scanned < second_heap_used);
        }
        if (objects.size() != 0) {
            auto trimmed = false;
            std::size_t trim_limit = objects.size();
            std::size_t index = trim_limit;
            do {
                auto const position = index;
                --index;
                auto const* const object = objects[index];
                if (object != nullptr && in_heap(object)) {
                    if (position == trim_limit) {
                        objects.pop_back();
                        trimmed = true;
                        trim_limit = index;
                    } else {
                        objects[index] = nullptr;
                        free_handles.push_back(static_cast<std::uint32_t>(index));
                    }
                    native_objects.erase(static_cast<std::uint32_t>(index));
                }
            } while (index != 0);
            if (trimmed) {
                for (auto const* list : {&states, &added_states}) {
                    for (auto const& listed : *list) {
                        listed->objects = objects.data();
                        listed->objects_end = objects.data() + objects.size();
                    }
                }
                for (auto* listed : removed_states) {
                    listed->objects = objects.data();
                    listed->objects_end = objects.data() + objects.size();
                }
            }
        }
        auto const previous_capacity = heap_capacity;
        std::swap(heap, second_heap);
        auto const collected_capacity = second_heap_capacity;
        auto const collected_used = second_heap_used;
        second_heap_capacity = previous_capacity;
        heap_capacity = collected_capacity;
        heap_used = collected_used;
        second_heap_used = 0;
    }
    allocation_count = 0;
    last_collection_time = static_cast<std::uint32_t>(System::milliseconds());
    garbage_collection_microseconds().fetch_add(System::nanoseconds_to_microseconds(System::profiling_clock_nanoseconds() - started));
}

namespace {
constexpr std::size_t HEADER_BYTES = 8;

constexpr std::size_t MAXIMUM_OBJECT_WORDS = 0x400000;

constexpr std::size_t MINIMUM_HEAP_WORDS = 100;

constexpr std::uint32_t MAXIMUM_OBJECT_COUNT = 1000000;

constexpr std::size_t RESERVED_HANDLE_SLOTS = 0x11;
}

void VirtualMachine::unlock_objects() {
    if (object_lock_count == 0) {
        Tools::intern_error("invalid object lock count");
    }
    --object_lock_count;
}

std::uint32_t VirtualMachine::register_object(std::uint8_t const* instruction_pointer, VMState* state, std::uint32_t* words, ObjectLock* lock) {
    if (lock != nullptr) {
        lock->words = words;
        auto* const previous = lock->virtual_machine;
        if (previous != this) {
            ++object_lock_count;
            if (previous != nullptr) {
                previous->unlock_objects();
            }
            lock->virtual_machine = this;
        }
    }
    if (!free_handles.empty()) {
        auto const handle = free_handles.back();
        free_handles.pop_back();
        objects[handle] = words;
        protect_ref(handle);
        return handle;
    }
    auto const count = objects.size();
    if (static_cast<std::uint32_t>(count) == MAXIMUM_OBJECT_COUNT) {
        throw_runtime_exception(state, instruction_pointer, out_of_memory_error_name());
    }
    try {
        objects.push_back(words);
        objects.resize(std::size_t{static_cast<std::uint32_t>(count + RESERVED_HANDLE_SLOTS)});
    } catch (std::bad_alloc const&) {
        throw_runtime_exception(state, instruction_pointer, out_of_memory_in_collection_error_name());
    }
    auto next = static_cast<std::uint32_t>(count);
    for (std::uint32_t added = 0; added < 16; ++added) {
        ++next;
        free_handles.push_back(next);
    }
    for (auto const& listed : states) {
        listed->objects = objects.data();
        listed->objects_end = objects.data() + objects.size();
    }
    for (auto* listed : removed_states) {
        listed->objects = objects.data();
        listed->objects_end = objects.data() + objects.size();
    }
    for (auto const& listed : added_states) {
        listed->objects = objects.data();
        listed->objects_end = objects.data() + objects.size();
    }
    auto const handle = static_cast<std::uint32_t>(count);
    protect_ref(handle);
    return handle;
}

std::uint32_t VirtualMachine::allocate(std::uint8_t const* instruction_pointer, VMState* state, std::size_t words, void const* header, bool clear,
                                       ObjectLock* lock) {
    if (object_lock_count != 0) {
        Tools::intern_error("trying to allocate memory while there are active object locks");
    }
    auto count = allocation_count;
    if (count != UINT32_MAX) {
        ++count;
        allocation_count = count;
    }
    auto const rounded = (words & 1) + words;
    if (state->allows_garbage_collection && collects_garbage_automatically != 0 && count >= 1000) {
        if ((count >> 5) > 0xc34 ||
            static_cast<std::uint32_t>(System::milliseconds()) - last_collection_time >= 1000) {
            collect_garbage(0);
        }
    }
    if (rounded > MAXIMUM_OBJECT_WORDS) {
        throw_runtime_exception(state, instruction_pointer, out_of_memory_error_name());
    }
    std::uint32_t* object = nullptr;
    if (heap == nullptr) {
        auto const capacity = rounded > MINIMUM_HEAP_WORDS ? rounded : MINIMUM_HEAP_WORDS;
        heap = std::make_unique_for_overwrite<std::uint32_t[]>(capacity);
        object = heap.get();
        heap_capacity = capacity;
        heap_used = rounded;
    } else {
        auto used = heap_used + rounded;
        if (used > heap_capacity) {
            collect_garbage(used < MAXIMUM_OBJECT_WORDS ? used : MAXIMUM_OBJECT_WORDS);
            used = heap_used + rounded;
            if (used > heap_capacity) {
                throw_runtime_exception(state, instruction_pointer, out_of_memory_error_name());
            }
        }
        object = heap.get() + heap_used;
        heap_used = used;
        if (object == nullptr) {
            throw_runtime_exception(state, instruction_pointer, out_of_memory_error_name());
        }
    }
    store_value(object, header);
    if (clear) {
        std::memset(object + 2, 0, rounded * sizeof(std::uint32_t) - HEADER_BYTES);
    }
    return register_object(instruction_pointer, state, object, lock);
}

std::uint32_t VirtualMachine::allocate_permanent(std::uint8_t const* instruction_pointer, VMState* state, std::size_t words, void const* header,
                                                 bool clear, ObjectLock* lock) {
    auto* object = permanent_objects.emplace_back(clear ? std::make_unique<std::uint32_t[]>(words) : std::make_unique_for_overwrite<std::uint32_t[]>(words)).get();
    store_value(object, header);
    return register_object(instruction_pointer, state, object, lock);
}
}
