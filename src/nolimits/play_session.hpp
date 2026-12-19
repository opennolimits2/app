#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <vector>

namespace engine {

struct FilePath;
struct JobState;

}

namespace engine::nlvm {

struct VMState;
struct VirtualMachine;

}

namespace nolimits {

struct NLSection;
struct ScriptCollection;
struct ScriptRunner;

void start_environment_scripts(std::vector<engine::IntrusivePointer<engine::nlvm::VMState>>* states);
void flush_script_entry(void* closure, std::int32_t* index);

void script_runner_start_scripts(ScriptRunner* runner, std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>>& queue);
bool script_runner_request_stop(ScriptRunner* runner, std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>>& queue);

}
