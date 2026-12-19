#include "nolimits/play_session.hpp"

#include "engine/allege.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/message_log.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/script_entity.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/train.hpp"

#include <cstddef>
#include <cstdint>
#include <new>
#include <string>

#ifdef EXTENSION
#include "nolimits/lua/lua_scripts.hpp"
#endif

namespace nolimits {
void NLCoaster::create_coaster_scripts(engine::JobState* job, ScriptRunner* runner) {
#ifdef EXTENSION
    if (lua::start_coaster_script(this)) {
        return;
    }
#endif
    engine::IntrusivePointer<ScriptEntity> const script_entity(create_script_entity(entity_id));
    script_collection.create_environment_scripts(job, runner, &script_states, static_cast<engine::RefObject*>(script_entity.get()), true, -1);
    start_environment_scripts(&script_states);
}

bool NLCoaster::start(engine::JobState* job, ScriptRunner* runner) {
    running = false;
    paused = false;
    emergency_stop = false;
    block_reset_pending = false;
    update_duration = 0;
    auto& log = message_log_owner->messages;
    log.errors.clear();
    log.warnings.clear();
    log.prefix.assign((name() + ": ").c_str());
    block_mode = BlockMode::automatic;
    auto const track_count = static_cast<std::uint32_t>(tracks.size());
    if (static_cast<std::int32_t>(track_count) >= 1) {
        for (std::uint32_t track_index = 0; track_index != track_count; ++track_index) {
            auto* const base_track = track_at(track_index).base_track;
            for (auto const& point : base_track->track_points) {
                auto* const trigger_point = point->as_track_trigger_point();
                if (trigger_point == nullptr) {
                    continue;
                }
                trigger_point->trigger->reset_train_counts();
            }
            if (base_track->temporary_triggers != nullptr) {
                for (auto const& temporary : *base_track->temporary_triggers) {
                    temporary->reset_train_counts();
                }
            }
        }
    }
    for (auto const& train : trains) {
        train->remove_from_track();
    }
    if (block_system != nullptr) {
        for (auto const& node : block_system->nodes) {
            node->train_mask = 0;
            node->train_count = 0;
        }
    }
    auto const special_track_count = static_cast<std::uint32_t>(special_tracks.size());
    if (static_cast<std::int32_t>(special_track_count) >= 1) {
        for (std::uint64_t index = 0; index != special_track_count; ++index) {
            auto const& special_tracks = this->special_tracks;
            ASSERT_VECTOR_INDEX(index, special_tracks.size());
            special_tracks[index]->initialize_state(job);
        }
    }
    if (block_reset_pending) {
        auto const first_train_length = trains.empty() ? 0.0 : trains[0]->length;
        if (block_system != nullptr) {
            for (auto const& node : block_system->nodes) {
                node->reset_ranges(first_train_length);
            }
            for (auto const& node : block_system->nodes) {
                node->clear_block_extension();
            }
        }
        for (auto* const node : block_nodes) {
            node->propagate_block_extension();
        }
        block_reset_pending = false;
    }
    if (validate_unique_names() && assign_trains_to_blocks(&message_log_owner->messages) &&
        validate_train_placement(&message_log_owner->messages)) {
        auto const section_track_count = static_cast<std::uint32_t>(tracks.size());
        if (static_cast<std::int32_t>(section_track_count) >= 1) {
            for (std::uint32_t track_index = 0; track_index != section_track_count; ++track_index) {
                for (auto* const section : track_at(track_index).segmentation()->sections) {
                    NLTrain* matched_train = nullptr;
                    double length = 0;
                    auto const train_count = static_cast<std::uint32_t>(trains.size());
                    if (static_cast<std::int32_t>(train_count) >= 1) {
                        for (std::uint64_t train_index = 0; train_index != train_count; ++train_index) {
                            ASSERT(trains.size() != train_index);
                            auto* const train = trains[train_index].get();
                            if (!train->on_track) {
                                continue;
                            }
                            if (train->block_node == nullptr) {
                                continue;
                            }
                            if (train->block_node->section != section) {
                                continue;
                            }
                            train->block_node->mark_train(static_cast<std::int32_t>(train_index));
                            TrackRange intersection;
                            intersection.track = {};
                            if (section->range.first_intersection_in(train->span_ranges, intersection)) {
                                length = intersection.length(TrackTrace::backbone);
                            }
                            matched_train = train;
                            break;
                        }
                    }
                    section->start(job, matched_train, length);
                }
            }
        }
        for (auto const& train : trains) {
            if (train->on_track) {
                train->start(job);
            }
        }
        for (auto const& node : block_system->nodes) {
            node->activate(block_mode);
        }
        switch (block_mode) {
        case BlockMode::full_manual:
            push_event({.source = nullptr, .train = nullptr, .parameter = 0, .type = CoasterEventType::full_manual_block_mode});
            break;
        case BlockMode::manual:
            push_event({.source = nullptr, .train = nullptr, .parameter = 0, .type = CoasterEventType::manual_block_mode});
            break;
        case BlockMode::automatic:
            push_event({.source = nullptr, .train = nullptr, .parameter = 0, .type = CoasterEventType::automatic_block_mode});
            break;
        default:
            break;
        }
        running = true;
        script_runner = runner;
        create_coaster_scripts(job, runner);
        for (auto const& train : trains) {
            if (train->on_track) {
                train->update_animations();
            }
        }
        update_scene_objects(nullptr);
        if (intern_refresh_pending) {
            build_train_edit_objects();
        }
    }
    if (running) {
        return true;
    }
    auto& finished_log = message_log_owner->messages;
    finished_log.errors.clear();
    finished_log.warnings.clear();
    return running;
}
}
