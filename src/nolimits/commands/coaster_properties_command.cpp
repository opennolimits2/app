#include "nolimits/commands/coaster_properties_command.hpp"

#include "engine/allege.hpp"
#include "engine/job_progress_step.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_properties_dialog.hpp"
#include "nolimits/coaster_properties_dialog_data.hpp"
#include "nolimits/coaster_properties_state.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t COASTER_PROPERTIES_CHANGES = 0x2000;
}

CoasterPropertiesCommand::CoasterPropertiesCommand(Park* owner, std::int32_t index, bool coaster_frozen)
    : ParkCommand(owner), was_frozen(coaster_frozen), coaster_index(index) {
    set_name("Coaster Properties");
}

CoasterPropertiesCommand::~CoasterPropertiesCommand() = default;

bool CoasterPropertiesCommand::execute(engine::JobState* job_state) {
    auto coaster = park->retain_coaster(coaster_index);
    auto* const target = coaster.get();
    if (first_execution) {
        first_execution = false;
        changed = false;
        original.fill_original_state(*target);
        auto accepted = false;
        {
            CoasterPropertiesDialogData data;
            data.fill_from(original, *target);
            std::vector<NLSection*> sections;
            auto const section_count = static_cast<std::int32_t>(target->block_nodes.size());
            sections.reserve(static_cast<std::size_t>(section_count));
            for (auto index = std::size_t{0}; section_count >= 1 && index != static_cast<std::uint32_t>(section_count); ++index) {
                ASSERT_VECTOR_INDEX(index, target->block_nodes.size());
                sections.push_back(target->block_nodes[index]->section);
            }
            accepted = data.run_dialog(&sections);
            if (accepted) {
                edited.collect_edited_state(data);
                changed = edited.differs_from_original(original);
            }
        }
        if (!accepted) {
            return false;
        }
    }
    target->set_name(edited.name);
    target->set_style_name(edited.style_name);
    target->set_scripts(edited.script_collection);
    target->mute_trains_roll = edited.mute_trains_roll;
    target->harness_sound = edited.harness_sound;
    target->set_friction_model_type(edited.friction_model_type);
    target->set_custom_friction(edited.custom_friction[0], edited.custom_friction[1]);
    auto const changes = COASTER_PROPERTIES_CHANGES;
    target->add_changes(changes);
    if (!changed) {
        return true;
    }
    if (was_frozen) {
        if (!job_state->progress_visible()) {
            engine::set_job_status(*job_state, "Updating Coaster", engine::JobStatusStyle::plain);
        }
        target->unfreeze(*job_state);
    }
    if (edited.style_id != original.style_id) {
        target->apply_style(*job_state, this, static_cast<CoasterStyleId>(edited.style_id));
    }
    target->set_style_settings(edited.style_settings);
    target->set_heartline_offset_source(edited.heartline_offset_source);
    target->set_operating_mode(static_cast<OperatingMode>(edited.operating_mode));
    if (&target->style_option_names != &edited.style_option_names) {
        assign_coaster_style_option_names(target->style_option_names, edited.style_option_names.data(),
                                          edited.style_option_names.data() + edited.style_option_names.size());
    }
    target->set_custom_heartline_offset(edited.custom_heartline_offset);
    target->set_train_setup(edited.train_setup, true);
    target->four_dimensional_center = edited.four_dimensional[0];
    target->default_four_dimensional_parameter = edited.four_dimensional[1];
    if (was_frozen) {
        target->freeze(*job_state);
    }
    return true;
}

void CoasterPropertiesCommand::undo(engine::JobState* job_state) {
    auto coaster = park->retain_coaster(coaster_index);
    auto* const target = coaster.get();
    target->set_name(original.name);
    target->set_style_name(original.style_name);
    target->set_scripts(original.script_collection);
    target->mute_trains_roll = original.mute_trains_roll;
    target->harness_sound = original.harness_sound;
    target->set_friction_model_type(original.friction_model_type);
    target->set_custom_friction(original.custom_friction[0], original.custom_friction[1]);
    auto const changes = COASTER_PROPERTIES_CHANGES;
    target->add_changes(changes);
    if (!changed) {
        return;
    }
    if (was_frozen) {
        if (!job_state->progress_visible()) {
            engine::set_job_status(*job_state, "Updating Coaster", engine::JobStatusStyle::plain);
        }
        target->unfreeze(*job_state);
    }
    if (edited.style_id != original.style_id) {
        target->apply_style(*job_state, nullptr, static_cast<CoasterStyleId>(original.style_id));
    }
    target->set_style_settings(original.style_settings);
    target->set_heartline_offset_source(original.heartline_offset_source);
    target->set_operating_mode(static_cast<OperatingMode>(original.operating_mode));
    if (&target->style_option_names != &original.style_option_names) {
        assign_coaster_style_option_names(target->style_option_names, original.style_option_names.data(),
                                          original.style_option_names.data() + original.style_option_names.size());
    }
    target->set_custom_heartline_offset(original.custom_heartline_offset);
    target->set_train_setup(original.train_setup, true);
    target->four_dimensional_center = original.four_dimensional[0];
    target->default_four_dimensional_parameter = original.four_dimensional[1];
    if (was_frozen) {
        target->freeze(*job_state);
    }
}
}
