#include "nolimits/software_occlusion_buffer_state.hpp"

#include "engine/allege.hpp"
#include "engine/owned_entity_extra_data_slot.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/user_interface.hpp"

namespace nolimits {
void SoftwareOcclusionBufferState::allocate_extra_data_slots() {
    final_entity_extra_data_slot.allocate();
    reflection_entity_extra_data_slot.allocate();
    refraction_entity_extra_data_slot.allocate();
    auto const final_slot = final_entity_extra_data_slot.index;
    auto const reflection_slot = reflection_entity_extra_data_slot.index;
    auto const refraction_slot = refraction_entity_extra_data_slot.index;
    ASSERT(final_slot != reflection_slot);
    ASSERT(final_slot != refraction_slot);
    ASSERT(refraction_slot != reflection_slot);
}
}
