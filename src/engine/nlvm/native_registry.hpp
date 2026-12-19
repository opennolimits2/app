#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/class_file_cache.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::nlvm {

struct VMNativeMethodRunFunction;

std::shared_ptr<std::string> intern_string(char const* text);
std::uint32_t next_native_type_id();
std::atomic<std::int32_t>& native_type_counter();

}
