#pragma once

#include "engine/entity.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/tick_entity_data.hpp"
#include "nolimits/main.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
struct CausticsManager : engine::Entity {
    CausticsManager();
    ~CausticsManager() override;
    void tick_in_parallel(engine::TickEntityData const* data) override;

    std::array<std::shared_ptr<engine::Texture>, 32> frame_textures;
    float phase = 0;
    std::int32_t frame_index = 0;
    std::int32_t next_frame_index = 0;
    float frame_weight = 0;
    float next_frame_weight = 0;

    bool load(engine::JobState& job);
};
}
