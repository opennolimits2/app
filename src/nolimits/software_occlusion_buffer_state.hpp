#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/coverage_buffer_helper.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/owned_entity_extra_data_slot.hpp"
#include "engine/view_state.hpp"
#include "engine/virtual_reality_device.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
struct SoftwareOcclusionBufferState {
    std::unique_ptr<engine::SoftwareOcclusionState> occlusion;
    std::unique_ptr<engine::CoverageBufferHelper> coverage_buffer;
    std::array<std::uint8_t, 3> views_pending{};
    engine::OwnedEntityExtraDataSlot final_entity_extra_data_slot;
    engine::OwnedEntityExtraDataSlot reflection_entity_extra_data_slot;
    engine::OwnedEntityExtraDataSlot refraction_entity_extra_data_slot;

    void allocate_extra_data_slots();
    void wait_for_refraction_occlusion(engine::RendererContext* context, bool head_mounted);
};
}
