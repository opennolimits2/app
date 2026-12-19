#include "nolimits/lua/coaster_binding.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/lua/block_binding.hpp"
#include "nolimits/lua/simulation_mutex.hpp"
#include "nolimits/lua/special_track_binding.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nolimits::lua {

namespace {

enum class BlockSystemEvent {
    auto_mode = 3,
    manual_block_mode = 4,
    full_manual_mode = 5,
    advance_forward_button = 6,
    advance_backward_button = 7,
};

struct PendingEvent {
    BlockSystemEvent type = {};
    std::int32_t parameter = 0;
};

std::unordered_map<NLCoaster*, sol::table>& controllers() {
    static auto* const tables = new std::unordered_map<NLCoaster*, sol::table>;
    return *tables;
}

Block block_by_name(Coaster const& coaster, std::string const& name) {
    std::lock_guard const lock(simulation_mutex());
    auto const* const system = coaster.coaster->block_system.get();
    if (system != nullptr) {
        for (auto const& [section_identifier, entry] : system->section_blocks) {
            if (entry.block != nullptr && entry.block->has_block && entry.section != nullptr && entry.section->section_settings()->name() == name) {
                return {.coaster = coaster.coaster, .section = section_identifier};
            }
        }
    }
    throw sol::error("Block '" + name + "' not found");
}

SpecialTrack special_track_by_name(Coaster const& coaster, std::string const& name) {
    std::lock_guard const lock(simulation_mutex());
    for (auto const& track : coaster.coaster->special_tracks) {
        if (track->name() == name) {
            return {.coaster = coaster.coaster, .track = track.get()};
        }
    }
    throw sol::error("SpecialTrack '" + name + "' not found");
}

void set_block_system_controller(Coaster const& coaster, sol::table controller) {
    controllers().insert_or_assign(coaster.coaster, std::move(controller));
}

template <typename Argument>
void call_handler(sol::table const& controller, char const* name, Argument const& argument) {
    sol::protected_function const handler = controller[name];
    auto const result = handler(argument);
    if (!result.valid()) {
        sol::error const error = result;
        std::fprintf(stderr, "lua: %s: %s\n", name, error.what());
    }
}

}

void bind_coaster(sol::table types) {
    types.new_usertype<Coaster>(
        "coaster", sol::no_constructor,
        "block_by_name", &block_by_name,
        "special_track_by_name", &special_track_by_name,
        "block_system_controller", sol::writeonly_property(&set_block_system_controller));
}

void dispatch_block_system_events(NLCoaster* coaster) {
    auto const entry = controllers().find(coaster);
    if (entry == controllers().end()) {
        return;
    }
    auto const& controller = entry->second;
    std::vector<PendingEvent> events;
    {
        std::lock_guard const lock(simulation_mutex());
        if (coaster->operating_mode == OperatingMode::scripted) {
            for (auto const& coaster_event : coaster->events) {
                auto const type = static_cast<std::int32_t>(coaster_event.type);
                if (type >= static_cast<std::int32_t>(BlockSystemEvent::auto_mode) &&
                    type <= static_cast<std::int32_t>(BlockSystemEvent::advance_backward_button)) {
                    events.push_back({.type = static_cast<BlockSystemEvent>(type), .parameter = coaster_event.parameter});
                }
            }
        }
    }
    for (auto const& event : events) {
        Block const block{.coaster = coaster, .section = static_cast<std::uint32_t>(event.parameter)};
        switch (event.type) {
        case BlockSystemEvent::auto_mode:
            call_handler(controller, "on_auto_mode", Coaster{.coaster = coaster});
            break;
        case BlockSystemEvent::manual_block_mode:
            call_handler(controller, "on_manual_block_mode", Coaster{.coaster = coaster});
            break;
        case BlockSystemEvent::full_manual_mode:
            call_handler(controller, "on_full_manual_mode", Coaster{.coaster = coaster});
            break;
        case BlockSystemEvent::advance_forward_button:
            call_handler(controller, "on_advance_forward_button", block);
            break;
        case BlockSystemEvent::advance_backward_button:
            call_handler(controller, "on_advance_backward_button", block);
            break;
        }
    }
}

void forget_block_system_controller(NLCoaster* coaster) {
    controllers().erase(coaster);
}

}
