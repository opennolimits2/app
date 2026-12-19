#pragma once

#include "engine/entity_message.hpp"
#include "engine/entity_message_user_defined.hpp"
#include "engine/frustum.hpp"
#include "engine/game_object_message.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
struct EditObjectVisibleIndicesMessage : engine::EntityMessageUserDefined {
    engine::Frustum const* frustum = nullptr;
    std::uint32_t render_layers = 0;
    std::vector<std::int64_t>* indices = nullptr;

    EditObjectVisibleIndicesMessage(engine::Frustum const* frustum, std::uint32_t render_layers, std::vector<std::int64_t>* indices);
};
}
