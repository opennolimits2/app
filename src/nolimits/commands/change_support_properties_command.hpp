#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/change_support_properties_command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct ChangeSupportPropertiesCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, std::uint32_t const* changes,
                                                    SupportProperties const* properties);

    std::vector<SupportPropertiesEntry> entries;
    SupportProperties properties;
    std::int32_t coaster_index = 0;
    std::uint32_t changes = 0;

    ChangeSupportPropertiesCommand(Park* owner, std::int32_t new_coaster_index, std::uint32_t const* new_changes,
                                     SupportProperties const* new_properties);
    ~ChangeSupportPropertiesCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    void execute_beam(SupportPropertiesEntry& entry, SupportBeam* beam, bool& changed) const;
    void execute_rail_connector(SupportPropertiesEntry& entry, SupportRailConnector* connector, bool& changed) const;
    void execute_footer(SupportPropertiesEntry& entry, SupportFooterNode* footer, bool& changed) const;
    void execute_free_node(SupportPropertiesEntry& entry, SupportFreeNode* free_node, bool& changed) const;
};
}
