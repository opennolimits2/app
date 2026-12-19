#include "nolimits/script_runner.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex.hpp"
#include "engine/nlvm/class_file_cache.hpp"
#include "engine/nlvm/class_name.hpp"
#include "engine/nlvm/protected_reference.hpp"
#include "engine/nlvm/string_constant.hpp"
#include "engine/nlvm/utf8_constant.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "nolimits/native_script_binding.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/script.hpp"
#include "nolimits/script_worker.hpp"
#include "nolimits/various_types.hpp"
#include "nolimits/virtual_machine_environment.hpp"
#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include <atomic>
#include <memory>
#include <utility>
#include <vector>

#ifdef EXTENSION
#include "nolimits/lua/lua_scripts.hpp"
#endif

namespace nolimits {
ScriptRunner::ScriptRunner(bool threaded_execution, bool sources_in_latin1, engine::FilePath const* path)
    : park_path(*path), threaded(threaded_execution), latin1_sources(sources_in_latin1) {
}

ScriptRunner::~ScriptRunner() {
    if (worker != nullptr) {
        std::atomic_ref{worker_running}.store(false, std::memory_order_release);
        worker->semaphore.post();
        worker->thread.join();
    }
    mutex.lock();
    scripts.clear();
    mutex.unlock();
}

void ScriptRunner::begin() {
    mutex.lock();
    for (auto const& script : scripts) {
        script->consumed_ticks_default_mode >>= 1;
        script->consumed_ticks_third_mode >>= 1;
        script->consumed_ticks_second_mode >>= 1;
        script->consumed_ticks_first_mode >>= 1;
        script->consumed_ticks_total = 0;
    }
    mutex.unlock();
}

void ScriptRunner::end(std::int32_t forces_worker_wake) {
    if (!threaded) {
        return;
    }
    if (!std::atomic_ref{worker_running}.load(std::memory_order_acquire)) {
        return;
    }
    if (worker == nullptr) {
        return;
    }
    if (forces_worker_wake != 0) {
        worker->semaphore.post();
        return;
    }
    if (std::atomic_ref{worker_signaled}.exchange(false, std::memory_order_acq_rel)) {
        worker->semaphore.post();
    }
}

void script_runner_begin(void* runner) {
    static_cast<ScriptRunner*>(runner)->begin();
#ifdef EXTENSION
    lua::tick();
#endif
}

void script_runner_end(void* runner, std::int32_t forces_worker_wake) {
    static_cast<ScriptRunner*>(runner)->end(forces_worker_wake);
}

namespace {
void remove_bindings(NLVirtualMachineEnvironment& environment, engine::nlvm::VMState* state) {
    if (environment.binding != nullptr && environment.binding->owner_state.get() == state) {
        environment.binding.reset();
    }
    auto& bindings = environment.bindings;
    for (auto index = bindings.size(); index != 0; --index) {
        if (bindings[index - 1]->owner_state.get() != state) {
            continue;
        }
        bindings.erase(bindings.begin() + (index - 1));
    }
}
}

void ScriptRunner::remove_scripts_without_states() {
    auto& scripts = this->scripts;
    for (auto index = scripts.size(); index != 0; --index) {
        if (!scripts[index - 1]->states.empty()) {
            continue;
        }
        scripts.erase(scripts.begin() + (index - 1));
    }
}

void ScriptRunner::release_state(engine::IntrusivePointer<engine::nlvm::VMState>& entry) {
    auto* const state = entry.get();
    if (state == nullptr) {
        return;
    }
    auto* const machine = state->virtual_machine;
    if (machine == nullptr) {
        return;
    }
    machine->run_mutex.lock();
    machine->remove_state(state);
    if (auto* const environment = NLVirtualMachineEnvironment::of_machine(machine); environment != nullptr) {
        remove_bindings(*environment, state);
    }
    entry.reset();
    machine->run_mutex.unlock();
    mutex.lock();
    remove_scripts_without_states();
    mutex.unlock();
}

void ScriptRunner::stop_environment_scripts(std::vector<engine::IntrusivePointer<engine::nlvm::VMState>>* states) {
    for (auto& entry : *states) {
        release_state(entry);
    }
    states->clear();
}

namespace {
constexpr std::size_t FIRST_FOLLOWING_CANDIDATE = 2;
}

engine::nlvm::VirtualMachine* ScriptRunner::find_shared_machine(Script const& script) const {
    for (auto const& machine : scripts) {
        if (machine->resource_base_path.text == script.class_path.text) {
            return machine.get();
        }
    }
    return nullptr;
}

engine::IntrusivePointer<engine::nlvm::VirtualMachine> ScriptRunner::create_machine(Script const& script) {
    engine::IntrusivePointer<engine::nlvm::ClassFileCache> const cache(new engine::nlvm::ClassFileCache(false));
    auto environment = std::make_unique<NLVirtualMachineEnvironment>(cache.get());
    auto const class_root = virtual_machine_class_root();
    engine::IntrusivePointer<engine::nlvm::VirtualMachine> machine(
        new engine::nlvm::VirtualMachine(std::move(environment), class_root, script.class_path, false, latin1_sources));
    scripts.push_back(machine);
    return machine;
}

void ScriptRunner::start_worker() {
    if (worker != nullptr) {
        return;
    }
    std::atomic_ref{worker_running}.store(true, std::memory_order_release);
    std::function<void()> const body = std::bind(&ScriptRunner::run_worker, this);
    worker = std::make_unique<ScriptWorker>(body);
    worker->thread.start();
}

void ScriptRunner::run_worker() {
    std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>> snapshot;
    std::atomic_ref{worker_signaled}.store(true, std::memory_order_release);
    worker->semaphore.wait();
    std::size_t start_index = 0;
    while (std::atomic_ref{worker_running}.load(std::memory_order_acquire)) {
        mutex.lock();
        auto const count = scripts.size();
        if (count > snapshot.size()) {
            snapshot.resize(count);
        }
        if (count == 0) {
            mutex.unlock();
            std::atomic_ref{worker_signaled}.store(true, std::memory_order_release);
            worker->semaphore.wait();
            continue;
        }
        for (std::size_t index = 0; index < count; ++index) {
            snapshot[index] = scripts[index];
        }
        mutex.unlock();
        auto const index = start_index < count ? start_index : 0;
        start_index = index;
        auto* const first = snapshot[index].get();
        auto collected = false;
        if (first->run_mutex.try_lock()) {
            collected = first->collect_garbage_if_due(false);
            first->run_mutex.unlock();
            if (collected) {
                start_index = index + 1;
            }
        }
        if (!collected && count >= FIRST_FOLLOWING_CANDIDATE) {
            auto any_collected = false;
            for (auto step = FIRST_FOLLOWING_CANDIDATE;;) {
                auto const wrapped = index + step - 1 < count ? std::size_t{0} : count;
                auto const base = index - wrapped;
                auto* const candidate = snapshot[step + base - 1].get();
                if (candidate->run_mutex.try_lock()) {
                    auto const candidate_collected = candidate->collect_garbage_if_due(false);
                    auto next = step + base;
                    if (next == count) {
                        next = 0;
                    }
                    if (candidate_collected) {
                        start_index = next;
                    }
                    any_collected = candidate_collected || any_collected;
                    candidate->run_mutex.unlock();
                }
                if (step >= count) {
                    break;
                }
                ++step;
                if (any_collected) {
                    break;
                }
            }
        }
        for (std::size_t released = 0; released < count; ++released) {
            snapshot[released].reset();
        }
        std::atomic_ref{worker_signaled}.store(true, std::memory_order_release);
        worker->semaphore.wait();
    }
}

engine::IntrusivePointer<engine::nlvm::VMState> ScriptRunner::create_script_state(engine::JobState* job, Script const* script, bool second_mode_blocked) {
    engine::IntrusivePointer<engine::nlvm::VirtualMachine> machine;
    if (script->class_path.text.empty()) {
        engine::log_notice("Empty class path detected: '%s'\n", script->class_name.c_str());
    }
    mutex.lock();
    if (script->shared_vm && !scripts.empty()) {
        machine = engine::IntrusivePointer<engine::nlvm::VirtualMachine>::retained(find_shared_machine(*script));
    }
    if (machine.get() == nullptr) {
        machine = create_machine(*script);
    }
    mutex.unlock();
    std::array<bool, 3> const compiler_flags = {false, false, park_package == nullptr};
    machine->run_mutex.lock();
    auto state = machine->create_state(job, &compiler_flags, script->class_name.c_str(), park_path);
    if (state.get() == nullptr) {
        machine->run_mutex.unlock();
        return state;
    }
    state->set_second_mode_blocked(second_mode_blocked);
    machine->run_mutex.unlock();
    for (auto const& [name, path] : script->resources) {
        state->add_resource(name, path);
    }
    if (threaded && worker == nullptr) {
        mutex.lock();
        start_worker();
        mutex.unlock();
    }
    return state;
}

namespace {
constexpr std::size_t CLASS_NAME_LIMIT = 20;

using MachineReference = engine::IntrusivePointer<engine::nlvm::VirtualMachine>;

struct MoreTicksFirst {
    bool operator()(MachineReference const& first, MachineReference const& second) const {
        return first->consumed_ticks_total > second->consumed_ticks_total;
    }
};

void append_class_names(std::string& report, std::vector<std::string>& names) {
    auto const count = names.size();
    std::sort(names.begin(), names.end());
    report.append(count == 1 ? "   Class: " : "   Classes: ");
    report.append(names[0].data(), names[0].size());
    for (std::size_t index = 1; index < count; ++index) {
        report.append(", ");
        if (index == CLASS_NAME_LIMIT) {
            report.append("...");
            return;
        }
        report.append(names[index].data(), names[index].size());
    }
}
}

void ScriptRunner::profiling_report(engine::FilePath const* base_path, std::size_t maximum_count, std::string* report) {
    report->clear();
    std::vector<MachineReference> machines;
    mutex.lock();
    machines.reserve(scripts.size());
    for (auto const& machine : scripts) {
        machines.push_back(machine);
    }
    mutex.unlock();
    if (machines.empty()) {
        return;
    }
    std::sort(machines.begin(), machines.end(), MoreTicksFirst{});
    double total_ticks = 0.0;
    for (auto const& machine : machines) {
        total_ticks += static_cast<double>(machine->consumed_ticks_total);
    }
    report->append("Most time consuming virtual machines\n");
    report->append("-------------------------------------------------------------------------------\n");
    if (total_ticks == 0.0) {
        report->append("No scripts running\n");
        return;
    }
    auto const shown = static_cast<std::uint32_t>(machines.size() < maximum_count ? machines.size() : maximum_count);
    if (static_cast<std::int32_t>(shown) < 1) {
        return;
    }
    std::vector<std::string> class_names;
    std::string line;
    std::int32_t number = 0;
    for (std::size_t index = 0; index != shown; ++index) {
        auto& machine = *machines[index].get();
        machine.run_mutex.lock();
        auto const state_count = machine.states.size();
        auto const ticks = machine.consumed_ticks_total;
        if (state_count == 0 || ticks == 0) {
            machine.run_mutex.unlock();
            continue;
        }
        engine::FilePath path = machine.resource_base_path;
        auto relocatable = path.text[0] == '/';
        if (!relocatable && path.protocol_separator() == -1) {
            relocatable = path.text[0] == '/';
        }
        if (relocatable && !base_path->text.empty()) {
            path.make_relative(*base_path, path, true);
        }
        {
            std::string display;
            path.get_text(display);
            ++number;
            engine::format_text(line, "%d: VM='%s' (%zu ", number, display.c_str(), state_count);
        }
        report->append(line.data(), line.size());
        report->append(state_count == 1 ? "script" : "scripts");
        auto const microseconds = engine::System::nanoseconds_to_microseconds(ticks);
        engine::format_text(line, ") (time: %" PRIu64 " \xc2\xb5sec  %.2f%%)", microseconds,
                          static_cast<double>(ticks) / total_ticks * 100.0);
        report->append(line.data(), line.size());
        class_names.clear();
        for (auto const& state : machine.states) {
            auto text = state->instance_class_name.to_string();
            if (text.empty()) {
                continue;
            }
            engine::nlvm::slashes_to_dots(text);
            if (std::find(class_names.begin(), class_names.end(), text) == class_names.end()) {
                class_names.push_back(std::move(text));
            }
        }
        if (!class_names.empty()) {
            append_class_names(*report, class_names);
        }
        report->append("\n");
        machine.run_mutex.unlock();
    }
}

namespace {
constexpr std::uint32_t YIELD_TIMED_WAIT = 1;

constexpr std::uint32_t yield_return_run_mode = 2;

constexpr std::uint32_t yield_push_run_mode = 3;
}

void ScriptRunner::resume_state(engine::nlvm::VMState* state) {
    state->yielded = false;
    state->instruction_pointer = state->yield_instruction_pointer;
}

bool ScriptRunner::script_needs_restart(engine::nlvm::VMState* state) const {
    auto* const machine = state->virtual_machine;
    machine->run_mutex.lock();
    auto const result = machine->contains_active_state(state);
    machine->run_mutex.unlock();
    return result;
}

void ScriptRunner::run_state(engine::nlvm::VMState* state, bool honors_wait_time) {
    if (!state->yielded) {
        return;
    }
    auto const kind = static_cast<std::uint32_t>(state->yield_parameters[0]);
    if (kind > yield_push_run_mode) {
        return;
    }
    if (kind == YIELD_TIMED_WAIT && honors_wait_time) {
        auto const wake_time = static_cast<std::uint32_t>(state->yield_parameters[1]);
        if (static_cast<std::uint32_t>(engine::System::milliseconds()) < wake_time) {
            return;
        }
    }
    if (kind == 0 || kind == YIELD_TIMED_WAIT) {
        resume_state(state);
        state->native_return_void();
        return;
    }
    auto const run_mode = static_cast<std::int32_t>(this->run_mode);
    resume_state(state);
    if (kind == yield_return_run_mode) {
        state->native_return_int(run_mode);
        return;
    }
    state->native_push_int(run_mode);
}

bool ScriptRunner::run_pending(engine::nlvm::VMState* state, bool honors_wait_time) {
    auto const machine = engine::IntrusivePointer<engine::nlvm::VirtualMachine>::retained(state->virtual_machine);
    if (machine == nullptr) {
        return false;
    }
    machine->run_mutex.lock();
    run_state(state, honors_wait_time);
    auto const result = machine->run_state(state);
    machine->run_mutex.unlock();
    return result;
}

namespace {
bool contains_path(std::vector<engine::FilePath> const& paths, engine::FilePath const& path) {
    for (auto const& candidate : paths) {
        if (candidate.text == path.text) {
            return true;
        }
    }
    return false;
}

void add_unique_path(std::vector<engine::FilePath>& paths, engine::FilePath const& path) {
    if (contains_path(paths, path)) {
        return;
    }
    paths.push_back(path);
}

void collect_state_resource_paths(std::vector<engine::FilePath>& paths, engine::nlvm::VirtualMachine const& instance) {
    for (auto const& state : instance.states) {
        for (auto const& [name, path] : state->resources) {
            add_unique_path(paths, path);
        }
    }
}

void collect_class_string_paths(std::vector<engine::FilePath>& paths, engine::nlvm::VirtualMachine const& instance) {
    engine::FilePath resolved;
    for (auto const& [name, vm_class] : instance.classes) {
        if (vm_class->system_class) {
            continue;
        }
        for (auto const string_index : vm_class->string_indices) {
            auto const* const indexed = vm_class->constant_pool.entries[string_index].get();
            auto const* const string_constant =
                indexed->tag == engine::nlvm::ConstantPoolTag::string ? static_cast<engine::nlvm::StringConstant const*>(indexed) : nullptr;
            auto const* const text_constant =
                vm_class->constant_with_tag<engine::nlvm::Utf8Constant>(string_constant->utf8_index, engine::nlvm::ConstantPoolTag::utf8);
            resolved.assign(instance.resource_base_path);
            engine::FilePath relative;
            relative.text = text_constant->text;
            resolved.append_path(relative);
            add_unique_path(paths, resolved);
        }
    }
}

std::int64_t total_resource_size(std::vector<engine::FilePath> const& paths) {
    std::int64_t total = 0;
    for (auto const& path : paths) {
        auto file = engine::open_file(path);
        if (file == nullptr) {
            continue;
        }
        if (file->exists()) {
            total = file->size() + total;
        }
    }
    return total;
}
}

void ScriptRunner::reset_statistics() {
    std::vector<engine::FilePath> paths;
    for (auto const& instance : scripts) {
        paths.clear();
        collect_state_resource_paths(paths, *instance);
        collect_class_string_paths(paths, *instance);
        auto const total = static_cast<std::uint64_t>(total_resource_size(paths));
        instance->consumed_ticks_default_mode = total;
        instance->consumed_ticks_third_mode = total;
        instance->consumed_ticks_second_mode = total;
        instance->consumed_ticks_first_mode = total;
    }
}
}
