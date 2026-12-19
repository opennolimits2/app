#pragma once

#include "engine/vector.hpp"
#include "nolimits/beam_node_type.hpp"
#include "nolimits/beam_profile.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/support_template_item.hpp"
#include "nolimits/support_template_or_prefab.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct NLCoaster;
struct Support;
struct SupportBeam;
struct SupportBeamNode;
struct SupportFooterNode;
struct SupportFreeNode;
struct SupportRailConnector;
struct Editor;
struct Supports;
struct Park;
struct SupportTemplateBeamItem;
struct SupportTemplateNodeItem;
struct SupportTemplateDirectNodeItem;
struct SupportTemplateFreeNodeItem;
struct SupportTemplateBeamNodeItem;
struct SupportTemplateFooterNode;
struct SupportTemplateRailConnectorItem;

struct SupportTemplate : SupportTemplateOrPrefab {
    ~SupportTemplate() override;

    std::vector<std::unique_ptr<SupportTemplateItem>> items;
    float origin_x = 0.0f;
    float free_node_origin_y = 0.0f;
    float origin_z = 0.0f;
    float footer_origin_y = 0.0f;

    void build_from_selected_supports(Supports* supports);
    void place(Editor* editor, Park* park, NLCoaster* coaster, engine::Vector3<float> const* position, std::int32_t track_index, bool select_placed,
               double step_coord) const;
    void place_on_track(Editor* editor, Park* park, NLCoaster* coaster, std::int32_t track_index, double vertex_span_position, bool select_placed) const;
    void place_free_node(Editor* editor, Park* park, NLCoaster* coaster, engine::Vector3<float> const* position, bool select_placed) const;
    void place_footer(Editor* editor, Park* park, NLCoaster* coaster, engine::Vector3<float> const* position, bool select_placed) const;

private:
    static void add_missing_support(std::vector<Support*>& supports, Support* support);
    static void sort_supports_by_dependency(std::vector<Support*>& supports);
    static std::unique_ptr<SupportTemplateItem> create_footer_node_item(SupportFooterNode const* node);
    static std::unique_ptr<SupportTemplateItem> create_free_node_item(SupportFreeNode const* node);
    static std::unique_ptr<SupportTemplateItem> create_beam_node_item(SupportBeamNode const* node, std::int32_t beam_item_index);
    static std::unique_ptr<SupportTemplateItem> create_rail_connector_item(SupportRailConnector const* connector);
    static std::unique_ptr<SupportTemplateItem> create_beam_item(SupportBeam const* beam, Support* const* first, std::size_t index);
};

}
