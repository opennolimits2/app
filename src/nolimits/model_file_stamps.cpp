#include "nolimits/model_file_stamps.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/intern/memory_file.hpp"
#include "nolimits/final_render_model_loading.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/section_device_meshes.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int64_t FILE_SIZE_LIMIT = 0x100000000;
}

bool ModelFileStamps::compute(engine::FilePath const* resolved_path, engine::FilePath const* original_path) {
    auto resolved_file = engine::open_file(*resolved_path);
    auto original_file = engine::open_file(*original_path);
    if (resolved_file == nullptr || original_file == nullptr) {
        return false;
    }
    engine::DateTime resolved_time;
    engine::DateTime original_time;
    if (!resolved_file->get_modification_time(resolved_time)) {
        return false;
    }
    if (!original_file->get_modification_time(original_time)) {
        return false;
    }
    auto const resolved_size = resolved_file->size();
    ASSERT(resolved_size < FILE_SIZE_LIMIT);
    resolved.size = static_cast<std::int32_t>(resolved_size);
    auto const original_size = original_file->size();
    ASSERT(original_size < FILE_SIZE_LIMIT);
    original.size = static_cast<std::int32_t>(original_size);
    resolved.modification_time.year = resolved_time.get_year();
    resolved.modification_time.packed_fields = resolved_time.get_packed_fields();
    original.modification_time.year = original_time.get_year();
    original.modification_time.packed_fields = original_time.get_packed_fields();
    return true;
}
}
