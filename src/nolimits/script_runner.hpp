#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"
#include "engine/semaphore.hpp"
#include "engine/thread.hpp"
#include "nolimits/script_worker.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct JobState;

}

namespace engine::nlvm {

struct VMState;
struct VMClass;
struct VirtualMachine;

}

namespace nolimits {

struct Script;

enum class ScriptRunMode {
    exit = 0,
    next_frame = 1,
    late_update = 2,
    late_init = 3,
};

enum class ScriptRunSelection {
    all = 0,
    late_update = 1,
    every_sub_step = 2,
    once_per_frame = 3,
};

engine::FilePath virtual_machine_class_root();

struct ScriptRunner {
    engine::FilePath park_path;
    std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>> scripts;
    engine::Mutex mutex;
    std::unique_ptr<ScriptWorker> worker;
    ScriptRunMode run_mode = ScriptRunMode::exit;
    bool worker_running = false;
    bool worker_signaled = false;
    bool threaded = false;
    bool latin1_sources = false;

    ScriptRunner(bool threaded_execution, bool sources_in_latin1, engine::FilePath const* path);
    ScriptRunner(ScriptRunner const&) = delete;
    ScriptRunner& operator=(ScriptRunner const&) = delete;
    ~ScriptRunner();
    void begin();
    void run_worker();
    void start_worker();
    void end(std::int32_t forces_worker_wake);
    engine::IntrusivePointer<engine::nlvm::VMState> create_script_state(engine::JobState* job, Script const* script, bool second_mode_blocked);
    void profiling_report(engine::FilePath const* base_path, std::size_t maximum_count, std::string* report);
    void release_state(engine::IntrusivePointer<engine::nlvm::VMState>& state);
    void run_state(engine::nlvm::VMState* state, bool honors_wait_time);
    bool run_pending(engine::nlvm::VMState* state, bool honors_wait_time);
    void reset_statistics();
    void remove_scripts_without_states();
    engine::nlvm::VirtualMachine* find_shared_machine(Script const& script) const;
    engine::IntrusivePointer<engine::nlvm::VirtualMachine> create_machine(Script const& script);
    bool script_needs_restart(engine::nlvm::VMState* state) const;
    void stop_environment_scripts(std::vector<engine::IntrusivePointer<engine::nlvm::VMState>>* states);

private:
    static void resume_state(engine::nlvm::VMState* state);
};

}
