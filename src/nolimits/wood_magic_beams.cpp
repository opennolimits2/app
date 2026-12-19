#include "nolimits/wood_magic_implementation.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/wood_magic.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t GENERATED_PREFAB_INDEX = -2;
constexpr std::int32_t rail_connector_kind = 2;
constexpr std::array<BeamType, 8> MARKER_BEAM_TYPES = {BeamType::wooden_beam, BeamType::wooden_beam, BeamType::wooden_beam, BeamType::wooden_beam,
                                                       BeamType::wooden_beam, BeamType::c_beam, BeamType::wooden_beam, BeamType::steel_cable};
constexpr std::array<float, 8> MARKER_BEAM_HEIGHTS = {
    0.0889f, 0.13335f, 0.13335f, 0.13335f,
    0.28575f, 0.254f, 0.0381f, 0.015f,
};
constexpr std::array<float, 8> MARKER_BEAM_WIDTHS = {
    0.13335f, 0.0635f, 0.0381f, 0.0635f,
    0.0889f, 0.0889f, 0.14335f, 0.015f,
};

}

template <typename Element>
Element* WoodMagicImplementation::checked_generated_node(std::vector<std::unique_ptr<Element>> const& nodes, std::uint64_t index) {
    ASSERT_VECTOR_INDEX(index, nodes.size());
    return nodes[index].get();
}

void WoodMagicImplementation::create_beams() {
    auto* const coaster = const_cast<NLCoaster*>(track->coaster());
    auto* const supports = coaster->supports.get();
    auto const initial_footer_nodes = supports->generated_footer_nodes.size();
    auto const initial_free_nodes = supports->generated_free_nodes.size();
    for (auto node = elements.nodes.begin(); node != elements.nodes.end(); ++node) {
        engine::Vector3<float> position = *node;
        position.y = third_gap + position.y;
        auto* const created = supports->add_generated_free_node(GENERATED_PREFAB_INDEX, &position);
        created->flags |= SupportFlag::generated;
    }
    for (auto fund = elements.funds.begin(); fund != elements.funds.end(); ++fund) {
        auto const heading = fund->heading;
        auto rotation = -heading;
        if (!(heading != 0.0f)) {
            rotation = std::signbit(rotation) ? 0.0f : rotation;
        }
        engine::Vector3<float> position = fund->position;
        position.y = third_gap + position.y;
        auto created_flags = support_flags_from_properties(1);
        auto* const created = supports->add_generated_footer_node(GENERATED_PREFAB_INDEX, &position, FooterType::wood_round, FooterConnectionStyle::extended_a,
                                                                  0xffffffff, &created_flags, rotation, fund->size);
        created->flags |= SupportFlag::generated;
    }
    std::vector<SupportBeam*> created_beams;
    created_beams.reserve(elements.tubes.size());
    SupportBeamFrames frames;
    for (auto tube = elements.tubes.begin(); tube != elements.tubes.end(); ++tube) {
        SupportNode* first_node = nullptr;
        switch (tube->node1_type) {
        case WoodMagicNodeType::fund_node:
            first_node = checked_generated_node(supports->generated_footer_nodes, initial_footer_nodes + static_cast<std::uint64_t>(static_cast<std::int64_t>(tube->node1_index)));
            break;
        case WoodMagicNodeType::free_node:
            first_node = checked_generated_node(supports->generated_free_nodes, initial_free_nodes + static_cast<std::uint64_t>(static_cast<std::int64_t>(tube->node1_index)));
            break;
        case WoodMagicNodeType::beam_node:
            first_node = node_of_beam_reference(elements.beam_node_references, created_beams, tube->node1_index);
            break;
        }
        SupportNode* second_node = nullptr;
        switch (tube->node2_type) {
        case WoodMagicNodeType::fund_node:
            second_node = checked_generated_node(supports->generated_footer_nodes, initial_footer_nodes + static_cast<std::uint64_t>(static_cast<std::int64_t>(tube->node2_index)));
            break;
        case WoodMagicNodeType::free_node:
            second_node = checked_generated_node(supports->generated_free_nodes, initial_free_nodes + static_cast<std::uint64_t>(static_cast<std::int64_t>(tube->node2_index)));
            break;
        case WoodMagicNodeType::beam_node:
            second_node = node_of_beam_reference(elements.beam_node_references, created_beams, tube->node2_index);
            break;
        }
        if (first_node == nullptr || second_node == nullptr) {
            created_beams.push_back(nullptr);
            continue;
        }
        auto const marker_index = static_cast<std::uint32_t>(tube->marker) - 1;
        auto beam_type = BeamType::wooden_beam;
        float beam_width = 0.0381f;
        float beam_height = 0.13335f;
        if (marker_index <= 7) {
            beam_type = MARKER_BEAM_TYPES[marker_index];
            beam_height = MARKER_BEAM_HEIGHTS[marker_index];
            beam_width = MARKER_BEAM_WIDTHS[marker_index];
        }
        auto beam_flags = generated_flags(tube->flags, static_cast<std::int32_t>(tube->flags & 3), SupportFlag::open_start_cap | SupportFlag::open_end_cap | SupportFlag::absolute_roll);
        auto* const beam = supports->add_generated_beam(GENERATED_PREFAB_INDEX, first_node, second_node, beam_type, &beam_flags, static_cast<std::uint32_t>(tube->material),
                                                        beam_width, beam_height, -tube->width);
        beam->flags |= SupportFlag::generated;
        beam->set_offsets(tube->profile.values[0], 0.0f, tube->profile.values[1], tube->profile.values[2]);
        beam->start_extension = tube->profile.values[3];
        beam->end_extension = tube->profile.values[4];
        for (std::uint64_t index = 0; index < tube->used_beam_nodes; ++index) {
            auto const& beam_node = tube->beam_nodes[index];
            auto const relative_position = tube->relative_beam_node_position(beam_node, beam, first_node, second_node, &frames);
            beam->add_beam_node(relative_position, beam_node.node_type);
        }
        created_beams.push_back(beam);
    }
    ASSERT(created_beams.size() == elements.tubes.size());
    for (auto catwalk = elements.catwalks.begin(); catwalk != elements.catwalks.end(); ++catwalk) {
        auto* const first_node = checked_generated_node(supports->generated_free_nodes, initial_free_nodes + static_cast<std::uint64_t>(static_cast<std::int64_t>(catwalk->first_frame)));
        auto* const second_node = checked_generated_node(supports->generated_free_nodes, initial_free_nodes + static_cast<std::uint64_t>(static_cast<std::int64_t>(catwalk->second_frame)));
        if (first_node == nullptr || second_node == nullptr) {
            continue;
        }
        auto catwalk_flags = generated_flags(catwalk->flags, 0, SupportFlag::open_start_cap);
        auto* const beam = supports->add_generated_beam(GENERATED_PREFAB_INDEX, first_node, second_node, BeamType::wooden_catwalk, &catwalk_flags,
                                                        static_cast<std::uint32_t>(catwalk->material), catwalk->start, catwalk->length, 0.0f);
        beam->flags |= SupportFlag::generated;
    }
    for (auto const& connector : elements.connectors) {
        engine::Matrix4x3rm<double> frame;
        track->matrix_at(TrackTrace::center, connector, true, frame);
        auto* const created = supports->add_rail_connector(GENERATED_PREFAB_INDEX, rail_connector_kind, 1, 0xff000000,
                                                           1.0f, &frame, track, &connector.value, false);
        created->flags |= SupportFlag::generated;
    }
}

}
