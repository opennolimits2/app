#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command_with_index.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
struct AddFooterNodeCommand : ParkCommandWithIndex {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, engine::Vector3<float> const* position, float rotation,
                                                    float height_offset, FooterType base_style, FooterConnectionStyle connection_style,
                                                    std::int32_t color, SupportFlag const* slot_bits, bool select);

    std::int32_t coaster_index = 0;
    engine::Vector3<float> position;
    float rotation = 0;
    float height_offset = 0;
    SupportFlag slot_bits{};
    std::int32_t color = 0;
    std::int32_t inserted_index = -1;
    FooterType base_style = FooterType::steel_box;
    FooterConnectionStyle connection_style = FooterConnectionStyle::simple;
    bool select = false;

    AddFooterNodeCommand(Park* owner, std::int32_t new_coaster_index, engine::Vector3<float> const* new_position, float new_rotation,
                           float new_height_offset, FooterType new_base_style, FooterConnectionStyle new_connection_style, std::int32_t new_color,
                           SupportFlag const* new_slot_bits, bool new_select);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    std::int32_t inserted_element_index() const override;
};
}
