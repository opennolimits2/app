#pragma once

#include "engine/job_state.hpp"
#include "engine/xml.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace nolimits {

enum class Placement;
struct NLCoaster;
struct NLCommand;
struct TrackPlacement;
struct Editor;
struct Park;
struct SupportNode;
struct Supports;

struct SupportsImportState {
    engine::JobState* job = nullptr;
    Park* park = nullptr;
    NLCoaster* coaster = nullptr;
    Editor* editor = nullptr;
    Supports* supports = nullptr;
    std::int32_t coaster_index = 0;
    std::map<std::string, SupportNode*> nodes;
    std::vector<SupportNode*> temporary_nodes;
    void import_free_node(engine::XMLTagElement* tag);
    void import_footer_node(engine::XMLTagElement* tag);
    void import_rail_connector(engine::XMLTagElement* tag);
    void import_prefab(engine::XMLTagElement* tag, std::int32_t nesting);
    void import_temporary_free_nodes(engine::XMLTagElement* tag);
    Placement locate_on_track(engine::XMLTagElement* tag, TrackPlacement& placement);
    void import_support_tags(engine::XMLTagElement* tag, std::int32_t nesting);
    void import_support_beam(engine::XMLTagElement* tag);

private:
    static std::int32_t created_index(NLCommand* command);
    bool take_new_identifier(engine::XMLTagElement* tag, std::string& identifier) const;
};

}
