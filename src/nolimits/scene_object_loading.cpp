#include "nolimits/scene_object.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "engine/job_state.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/texture_load_options.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {

engine::SharedResourceClass& scene_object_with_extra_data_resource_class() {
    static engine::SharedResourceClass resource_class;
    return resource_class;
}

engine::SharedResourceClass& scene_object_resource_class() {
    static engine::SharedResourceClass resource_class;
    return resource_class;
}

namespace {
constexpr std::int32_t coaster_instances_mode = 3;
constexpr std::int32_t shared_instances_mode = 0;
constexpr std::uint8_t load_flags_mask = 0x1f;
constexpr std::uint8_t initialized_load_flag = 0x8;
}

std::shared_ptr<NLSceneObject> Park::load_scene_object(engine::JobState& job, engine::FilePath const& path, std::int32_t load_mode,
                                                         CoasterStyleSettings const* options, std::int32_t* result) {
    if (path.text.empty()) {
        engine::Tools::intern_error("getSceneObject with empty path");
    }
    if (!path.is_absolute_or_protocol()) {
        engine::Tools::intern_error("getSceneObject with invalid path");
    }
    auto const load_request_flag = static_cast<std::uint8_t>(static_cast<std::uint8_t>(*result) & load_flags_mask);
    if (load_mode == coaster_instances_mode) {
        for (auto const& instance : coaster_scene_object_instances) {
            if (instance->scene_object->matches(path, options, load_request_flag)) {
                return instance->scene_object;
            }
        }
    } else if (load_mode == shared_instances_mode) {
        for (auto const& instance : scene_object_instances) {
            if (instance == nullptr) {
                continue;
            }
            if (instance->scene_object->matches(path, options, load_request_flag)) {
                return instance->scene_object;
            }
        }
    }
    engine::ScopedSharedResourceKey scoped;
    auto const requested_load_mode = static_cast<std::uint8_t>(load_mode);
    engine::SharedResourceKey payload;
    payload.append(sizeof(requested_load_mode), &requested_load_mode, false);
    payload.append(sizeof(*result), result, false);
    auto const* resource_type = scene_object_resource_class().name.data();
    if (options != nullptr) {
        options->serialize(payload, false);
        resource_type = scene_object_with_extra_data_resource_class().name.data();
    }
    if (!engine::build_resource_key(job, scoped.key, resource_type, payload.bytes.size(), payload.bytes.data(), path)) {
        return NLSceneObject::create(path, this, load_mode, nullptr, &load_request_flag);
    }
    auto loaded = engine::get_shared_resource_as<NLSceneObject>(scoped.key);
    if (loaded != nullptr) {
        if ((loaded->load_flags & initialized_load_flag) == 0) {
            loaded.get()->initialize(&job);
        }
        return loaded;
    }
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    loaded = NLSceneObject::create(path, this, load_mode, options, &load_request_flag);
    auto* const scene_object = loaded.get();
    scene_object->initialize(&job);
    engine::register_shared_resource(scoped.key, loaded);
    return loaded;
}
}
