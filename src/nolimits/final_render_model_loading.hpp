#pragma once

#include "engine/date_time.hpp"
#include "engine/file.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/scene_model.hpp"
#include "engine/file_path.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/shared_resource.hpp"
#include "engine/prog_mesh_check_scene_callback.hpp"
#include "nolimits/cache_file_manager.hpp"
#include "nolimits/template_collision.hpp"
#include "nolimits/final_render_model_flags.hpp"
#include "nolimits/final_render_element.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <typeinfo>

namespace engine {
struct File;
struct JobState;
struct SharedResourceClass;
struct SharedResourceKey;
}

namespace nolimits {
struct CacheFileManager;
struct CoasterStyleSettings;
struct ModuleEntry;
struct CoasterIntern;
struct PathTable;

struct FileStamp {
    engine::DateTime modification_time;
    std::int32_t size = 0;
};

engine::SharedResourceClass& final_render_model_resource_class();

constexpr std::uint32_t MODEL_CACHE_HEADER_SIZE = 0x18;
constexpr auto NLPM_EXTENSION = ".nlpm";
constexpr auto NLPMX_EXTENSION = ".nlpmx";

}
