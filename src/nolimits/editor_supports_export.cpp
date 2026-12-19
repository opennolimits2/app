#include "nolimits/editor_import_export_commands.hpp"

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/xml.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_xml.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t prefab_connector_kind = 1;

template <typename Element, typename Export>
void export_all(std::vector<std::unique_ptr<Element>> const& vector, Export&& export_element) {
    auto const count = static_cast<std::uint32_t>(vector.size());
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::uint64_t index = 0; index != count; ++index) {
        export_element(checked_support_element(vector, index));
    }
}

}

void export_supports(Park*, NLCoaster* coaster) {
    engine::FilePath chosen_path;
    std::string default_name = coaster->name();
    default_name.append("_supports.xml");
    auto accepted = false;
    {
        engine::FilePath default_path(default_name);
        accepted = choose_file("Export Supports to XML File", ".xml", "41fb4636-f538-43f9-abea-2b4475a27508", &default_path, "XML file (*.xml)|*.xml||", &chosen_path, nullptr);
    }
    if (!accepted) {
        return;
    }
    engine::ClassicLocaleScope const locale;
    engine::JobState job;
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    SupportXmlIdentifiers identifiers;
    document.latin1 = false;
    auto* const root = document.create_root("root");
    auto* const supports_tag = root->add_tag_element("supports");
    auto* const supports = coaster->supports.get();
    if (supports != nullptr) {
        auto const track_count = coaster->custom_tracks.size();
        if (static_cast<std::int32_t>(track_count) >= 1) {
            for (std::uint64_t track_index = 0; track_index != static_cast<std::uint32_t>(track_count); ++track_index) {
                auto* const track = coaster->custom_track_at(static_cast<std::int32_t>(track_index));
                auto const point_count = track->support_track_point_count();
                for (std::int32_t point_index = 0; point_index < point_count; ++point_index) {
                    auto* const point = track->support_track_point(point_index);
                    auto* const connector = point->rail_connector.get();
                    if (connector == nullptr) {
                        continue;
                    }
                    auto const coord = track->step_coord_from_vertex_span_position(point->vertex_span_position);
                    auto const center_rails_coord = track->trace_distance(TrackTrace::center, coord);
                    if (static_cast<std::uint32_t>(connector->kind) != prefab_connector_kind) {
                        export_support_rail_connector(identifiers, supports_tag, connector, center_rails_coord,
                                                      static_cast<std::int32_t>(track_index));
                        continue;
                    }
                    supports->export_prefab(identifiers, supports_tag, point, connector, center_rails_coord, static_cast<std::int32_t>(track_index));
                }
            }
        }
        export_all(supports->free_nodes, [&](SupportFreeNode* node) { node->export_xml(identifiers, supports_tag); });
        export_all(supports->footer_nodes, [&](SupportFooterNode* node) { node->export_xml(identifiers, supports_tag); });
        export_all(supports->beams, [&](SupportBeam* beam) { export_support_beam(identifiers, supports_tag, beam); });
    }
    document.format("  ");
    document.save_with_backup(job, chosen_path, nullptr);
}
}
