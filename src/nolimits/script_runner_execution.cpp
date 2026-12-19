#include "engine/engine.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/nlvm/protected_reference.hpp"
#include "engine/nlvm/state_predicate.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/native_script_binding.hpp"
#include "nolimits/play_session.hpp"
#include "nolimits/script_runner.hpp"
#include "nolimits/various_types.hpp"
#include "nolimits/virtual_machine_environment.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
engine::nlvm::ClassName& callback_simulator_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/Simulator", .length = 29});
    return name;
}

engine::nlvm::MethodReference& simulator_next_frame_method() {
    static engine::nlvm::MethodReference method("nextFrame", "()V");
    return method;
}

engine::nlvm::ClassName& callback_coaster_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/Coaster", .length = 27});
    return name;
}

engine::nlvm::MethodReference& coaster_handle_scripted_block_system_events_method() {
    static engine::nlvm::MethodReference method("handleScriptedBlockSystemEvents", "()V");
    return method;
}

namespace {

struct ScriptStatePredicate : engine::nlvm::StatePredicate {
    ScriptStatePredicate(ScriptRunner* script_runner, ScriptRunSelection run_selection, std::uint8_t honors_wait_time)
        : runner(script_runner), selection(run_selection), honors_wait_time(honors_wait_time) {}
    bool accepts(engine::nlvm::VMState* state) override;

    ScriptRunner* runner = nullptr;
    ScriptRunSelection selection = ScriptRunSelection::all;
    std::uint8_t honors_wait_time = 0;
};

struct FlushClosure {
    std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>>* queue = nullptr;
};

bool ScriptStatePredicate::accepts(engine::nlvm::VMState* state) {
    if (selection == ScriptRunSelection::once_per_frame) {
        if (state->second_mode_blocked != 0) {
            return false;
        }
    } else if (selection == ScriptRunSelection::every_sub_step) {
        if (state->second_mode_blocked == 0) {
            return false;
        }
    } else if (selection == ScriptRunSelection::late_update) {
        if (state->first_mode_blocked == 0) {
            return false;
        }
    }
    runner->run_state(state, honors_wait_time != 0);
    return true;
}

std::int32_t* collection_counter(engine::nlvm::VirtualMachine* script, ScriptRunSelection selection) {
    if (selection == ScriptRunSelection::once_per_frame) {
        return &script->third_mode_count;
    }
    if (selection == ScriptRunSelection::every_sub_step) {
        return &script->second_mode_count;
    }
    return &script->first_mode_count;
}

std::uint64_t& execution_ticks_for_mode(engine::nlvm::VirtualMachine* script, ScriptRunSelection selection) {
    if (selection == ScriptRunSelection::once_per_frame) {
        return script->consumed_ticks_third_mode;
    }
    if (selection == ScriptRunSelection::every_sub_step) {
        return script->consumed_ticks_second_mode;
    }
    if (selection == ScriptRunSelection::late_update) {
        return script->consumed_ticks_first_mode;
    }
    return script->consumed_ticks_default_mode;
}

void sort_collected_scripts(std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>>& queue, ScriptRunSelection selection) {
    if (selection == ScriptRunSelection::late_update) {
        std::sort(queue.begin(), queue.end(), ConsumedTicksGreater<&engine::nlvm::VirtualMachine::consumed_ticks_first_mode>{});
    } else if (selection == ScriptRunSelection::every_sub_step) {
        std::sort(queue.begin(), queue.end(), ConsumedTicksGreater<&engine::nlvm::VirtualMachine::consumed_ticks_second_mode>{});
    } else if (selection == ScriptRunSelection::once_per_frame) {
        std::sort(queue.begin(), queue.end(), ConsumedTicksGreater<&engine::nlvm::VirtualMachine::consumed_ticks_third_mode>{});
    } else {
        std::sort(queue.begin(), queue.end(), ConsumedTicksGreater<&engine::nlvm::VirtualMachine::consumed_ticks_default_mode>{});
    }
}
}

bool script_runner_run(void* runner_pointer, std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>>& queue, std::int32_t honors_wait_time,
                       engine::JobState* job, ScriptRunSelection selection, std::int32_t resets_statistics) {
    auto* const runner = static_cast<ScriptRunner*>(runner_pointer);
    std::uint8_t succeeded = 0;
    std::int32_t finished = 0;
    queue.clear();
    runner->mutex.lock();
    if (resets_statistics != 0) {
        runner->reset_statistics();
    }
    for (auto const& script : runner->scripts) {
        if (selection != ScriptRunSelection::all) {
            if (std::atomic_ref<std::int32_t>{*collection_counter(script.get(), selection)}.load(std::memory_order_acquire) < 1) {
                continue;
            }
        }
        queue.push_back(script);
    }
    runner->mutex.unlock();
    if (queue.empty()) {
        return false;
    }
    sort_collected_scripts(queue, selection);
    auto const count = static_cast<std::int32_t>(queue.size());
    std::unique_ptr<engine::JobProgressStep> progress;
    if (job != nullptr) {
        progress.reset(new engine::JobProgressStep(job, static_cast<std::uint64_t>(static_cast<std::int64_t>(count))));
    }
    ScriptStatePredicate predicate(runner, selection, static_cast<std::uint8_t>(honors_wait_time));
    engine::ParallelOptions const options = {.thread_count = engine::engine_thread_count, .priority = engine::parallel_priority()};
    options.parallel_for_each(0, count, [&](std::int32_t index) {
        auto* const script = queue[index].get();
        script->run_mutex.lock();
        auto const started = engine::System::profiling_clock_nanoseconds();
        if (script->run_states(&predicate)) {
            std::atomic_ref{succeeded}.store(1, std::memory_order_release);
        }
        auto const elapsed = engine::System::profiling_clock_nanoseconds() - started;
        execution_ticks_for_mode(script, selection) += elapsed;
        script->consumed_ticks_total += elapsed;
        script->run_mutex.unlock();
        queue[index].reset();
        if (progress != nullptr) {
            auto const previous = std::atomic_ref{finished}.fetch_add(1, std::memory_order_acq_rel);
            if (engine::parallel_thread_index() == 0) {
                progress.get()->update(static_cast<std::uint64_t>(static_cast<std::int64_t>(previous + 1)), nullptr);
            }
        }
    });
    queue.clear();
    return std::atomic_ref{succeeded}.load(std::memory_order_acquire) != 0;
}

void script_runner_flush(void* runner_pointer, std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>>& queue) {
    auto* const runner = static_cast<ScriptRunner*>(runner_pointer);
    queue.clear();
    runner->mutex.lock();
    auto const locked_size = runner->scripts.size();
    queue = runner->scripts;
    runner->mutex.unlock();
    FlushClosure closure = {.queue = &queue};
    engine::ParallelOptions const options = {.thread_count = engine::engine_thread_count, .priority = engine::parallel_priority()};
    options.parallel_for_each(0, static_cast<std::int32_t>(locked_size), [&](std::int32_t index) {
        flush_script_entry(&closure, &index);
    });
    queue.clear();
}

namespace {
void run_callback(engine::nlvm::VirtualMachine* machine, engine::nlvm::VMState* state, NativeScriptBinding* binding,
                  engine::nlvm::ClassName const* class_name, engine::nlvm::MethodReference const* method) {
    auto const retained_state = engine::IntrusivePointer<engine::nlvm::VMState>::retained(state);
    state->begin_call(binding->reference, class_name, method, true);
    machine->run_state(state);
}

}

void NLVirtualMachineEnvironment::run_callbacks(engine::nlvm::VirtualMachine* machine) {
    if (auto* const own_binding = binding.get(); own_binding != nullptr) {
        if (auto* const state = own_binding->bound_state.get(); state != nullptr) {
            run_callback(machine, state, own_binding, &callback_simulator_class_name(), &simulator_next_frame_method());
        }
    }
    if (bindings.empty()) {
        return;
    }
    std::vector<NativeScriptBinding*> pending;
    pending.reserve(bindings.size());
    for (auto const& entry : bindings) {
        pending.push_back(entry.get());
    }
    for (auto* const candidate : pending) {
        auto* const state = candidate->bound_state.get();
        if (state == nullptr) {
            continue;
        }
        auto const still_bound = [candidate](auto const& entry) { return entry.get() == candidate; };
        if (std::find_if(bindings.begin(), bindings.end(), still_bound) == bindings.end()) {
            continue;
        }
        run_callback(machine, state, candidate, &callback_coaster_class_name(), &coaster_handle_scripted_block_system_events_method());
    }
}

void flush_script_entry(void* closure_pointer, std::int32_t* index) {
    auto& closure = *static_cast<FlushClosure*>(closure_pointer);
    auto const slot = static_cast<std::int64_t>(*index);
    auto* const machine = (*closure.queue)[slot].get();
    machine->run_mutex.lock();
    if (auto* const environment = NLVirtualMachineEnvironment::of_machine(machine); environment != nullptr) {
        environment->run_callbacks(machine);
    }
    machine->run_mutex.unlock();
    (*closure.queue)[slot].reset();
}

}
