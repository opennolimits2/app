#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct RenderMovingObject;
}

namespace nolimits {
struct SkyReference {
    engine::IntrusivePointer<engine::RenderMovingObject> object;

    SkyReference() = default;
    ~SkyReference();
    SkyReference(SkyReference const&) = delete;
    SkyReference& operator=(SkyReference const&) = delete;
    void load_dome(engine::JobState& job, bool upper_half, bool rotate_up_down, engine::FilePath const& first_face, engine::FilePath const& second_face,
                   engine::FilePath const& third_face, engine::FilePath const& fourth_face, engine::FilePath const& fifth_face,
                   engine::FilePath const& sixth_face, std::int32_t render_layers, float radius, float horizon);
};
}
