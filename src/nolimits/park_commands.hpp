#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct Park;
struct SceneObjectInstance;
enum class InitialView;

engine::IntrusivePointer<NLCommand> create_change_lock_command(Park* park, std::int32_t instance_index, bool locked);
engine::IntrusivePointer<NLCommand> create_change_hide_command(Park* park, std::int32_t instance_index, bool hidden);

}
