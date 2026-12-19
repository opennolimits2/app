#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/intersection.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/pick_mementos.hpp"
#include "nolimits/scene_object_memento.hpp"
#include "nolimits/signed_low_word.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_beam_nodes_pick_object.hpp"
#include "nolimits/support_beams_pick_object.hpp"
#include "nolimits/support_footer_nodes_pick_object.hpp"
#include "nolimits/support_free_nodes_pick_object.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_owning_multi_object_pick_object.hpp"
#include "nolimits/track_point.hpp"

#include <array>
#include <cstdint>

namespace nolimits {

namespace {
constexpr std::int32_t FREE_NODE_LINE = 0x3e5;
constexpr std::int32_t BEAM_LINE = 0x407;
constexpr std::int32_t FOOTER_NODE_LINE = 0x413;

engine::Vector3<float> support_position(void* element) {
    SupportBeamFrames frames;
    return static_cast<SupportNode*>(static_cast<Support*>(element))->position(&frames);
}
}

template <auto Supports::*nodes>
bool SupportsOwningMultiObjectPickObject::node_pick_available(std::uint64_t index) const {
    if (owner_supports == nullptr) {
        return false;
    }
    return index < static_cast<std::uint64_t>(signed_low_word((owner_supports->*nodes).size()));
}

template <auto Supports::*nodes, std::int32_t line>
void SupportsOwningMultiObjectPickObject::set_node_pick_selected(bool selected, std::uint64_t index) {
    if (owner_supports == nullptr) {
        return;
    }
    auto const& vector = owner_supports->*nodes;
    if (index >= static_cast<std::uint64_t>(signed_low_word(vector.size()))) {
        return;
    }
    auto const at = signed_low_word(index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), vector.size());
    vector[at]->selected = selected;
}

template <auto Supports::*nodes, std::int32_t line>
bool SupportsOwningMultiObjectPickObject::node_pick_selected(std::uint64_t index) const {
    if (owner_supports == nullptr) {
        return false;
    }
    auto const& vector = owner_supports->*nodes;
    if (index >= static_cast<std::uint64_t>(signed_low_word(vector.size()))) {
        return false;
    }
    auto const at = signed_low_word(index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), vector.size());
    return vector[at]->selected;
}

template <auto Supports::*nodes, std::int32_t line>
Support* SupportsOwningMultiObjectPickObject::node_pick_at(std::uint64_t index) const {
    if (owner_supports == nullptr) {
        return nullptr;
    }
    auto const& vector = owner_supports->*nodes;
    if (index >= static_cast<std::uint64_t>(signed_low_word(vector.size()))) {
        return nullptr;
    }
    auto const at = signed_low_word(index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), vector.size());
    return std::to_address(vector[at]);
}

template <auto Supports::*nodes, std::int32_t line>
engine::Vector3<float> SupportsOwningMultiObjectPickObject::node_pick_position(std::uint64_t index) const {
    if (owner_supports == nullptr) {
        return {};
    }
    auto const& vector = owner_supports->*nodes;
    if (index >= static_cast<std::uint64_t>(signed_low_word(vector.size()))) {
        return {};
    }
    auto const at = signed_low_word(index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), vector.size());
    return support_position(std::to_address(vector[at]));
}

bool SupportFreeNodesPickObject::pick_available(std::uint64_t index) const {
    return node_pick_available<&Supports::free_nodes>(index);
}

void SupportFreeNodesPickObject::set_pick_selected(bool selected, std::uint64_t index) {
    set_node_pick_selected<&Supports::free_nodes, FREE_NODE_LINE>(selected, index);
}

bool SupportFreeNodesPickObject::pick_selected(std::uint64_t index) const {
    return node_pick_selected<&Supports::free_nodes, FREE_NODE_LINE>(index);
}

engine::Vector3<float> SupportFreeNodesPickObject::pick_position(std::uint64_t index) const {
    return node_pick_position<&Supports::free_nodes, FREE_NODE_LINE>(index);
}

Support* SupportFreeNodesPickObject::pick_at(std::uint64_t index) {
    return node_pick_at<&Supports::free_nodes, FREE_NODE_LINE>(index);
}

bool SupportFooterNodesPickObject::pick_available(std::uint64_t index) const {
    return node_pick_available<&Supports::footer_nodes>(index);
}

void SupportFooterNodesPickObject::set_pick_selected(bool selected, std::uint64_t index) {
    set_node_pick_selected<&Supports::footer_nodes, FOOTER_NODE_LINE>(selected, index);
}

bool SupportFooterNodesPickObject::pick_selected(std::uint64_t index) const {
    return node_pick_selected<&Supports::footer_nodes, FOOTER_NODE_LINE>(index);
}

engine::Vector3<float> SupportFooterNodesPickObject::pick_position(std::uint64_t index) const {
    return node_pick_position<&Supports::footer_nodes, FOOTER_NODE_LINE>(index);
}

Support* SupportFooterNodesPickObject::pick_at(std::uint64_t index) {
    return node_pick_at<&Supports::footer_nodes, FOOTER_NODE_LINE>(index);
}

bool SupportBeamsPickObject::pick_available(std::uint64_t index) const {
    return node_pick_available<&Supports::beams>(index);
}

void SupportBeamsPickObject::set_pick_selected(bool selected, std::uint64_t index) {
    set_node_pick_selected<&Supports::beams, BEAM_LINE>(selected, index);
}

bool SupportBeamsPickObject::pick_selected(std::uint64_t index) const {
    return node_pick_selected<&Supports::beams, BEAM_LINE>(index);
}

Support* SupportBeamsPickObject::pick_at(std::uint64_t index) {
    return node_pick_at<&Supports::beams, BEAM_LINE>(index);
}

engine::Vector3<float> SupportBeamNodesPickObject::pick_position(std::uint64_t index) const {
    if (beam == nullptr) {
        return {};
    }
    auto const size = beam->beam_nodes.size();
    if (index >= static_cast<std::uint64_t>(signed_low_word(size))) {
        return {};
    }
    auto const at = signed_low_word(index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), size);
    return support_position(beam->beam_nodes[at].get());
}

namespace {
constexpr std::uint32_t SUPPORTS_CHANGES = 0x4000;

}

template <typename Vector>
auto* SupportsOwningMultiObjectPickObject::supports_element(Vector const& vector, std::uint64_t index) {
    auto const at = signed_low_word(index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), vector.size());
    return std::to_address(vector[at]);
}

template <typename Memento>
Memento* PickObject::begin_pick_memento(std::uint64_t index, std::uint64_t argument) {
    auto const selected = pick_selected(index);
    return new Memento(index, argument, selected);
}

engine::IntrusivePointer<engine::RefObject> SupportFreeNodesPickObject::create_pick_memento(std::uint64_t index, std::uint64_t argument) {
    engine::IntrusivePointer<engine::RefObject> result;
    if (owner_supports == nullptr) {
        return result;
    }
    auto const& nodes = owner_supports->free_nodes;
    if (index >= static_cast<std::uint64_t>(signed_low_word(nodes.size()))) {
        return result;
    }
    auto const* const node = supports_element(nodes, index);
    auto* const memento = begin_pick_memento<FreeNodePickMemento>(index, argument);
    memento->payload.position = node->free_position;
    memento->payload.flags = static_cast<std::int32_t>(node->flags);
    result.reset(memento);
    return result;
}

bool SupportFreeNodesPickObject::restore_pick_memento(engine::RefObject* memento) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<FreeNodePickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (owner_supports == nullptr) {
        return false;
    }
    auto const& nodes = owner_supports->free_nodes;
    if (restored->pick_index >= static_cast<std::uint64_t>(signed_low_word(nodes.size()))) {
        return false;
    }
    auto* const node = supports_element(nodes, restored->pick_index);
    node->free_position = restored->payload.position;
    node->flags = static_cast<SupportFlag>(restored->payload.flags);
    owner_supports->add_coaster_supports_changes();
    return true;
}

bool SupportFreeNodesPickObject::modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<FreeNodePickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (owner_supports == nullptr) {
        return false;
    }
    auto const index = restored->pick_index;
    if (index >= static_cast<std::uint64_t>(signed_low_word(owner_supports->free_nodes.size()))) {
        return false;
    }
    if (!is_translation_move_type(type)) {
        return false;
    }
    auto* const node = supports_element(owner_supports->free_nodes, index);
    auto position = engine::translated(restored->payload.position, *delta);
    clamp_to_park_bounds(position);
    node->free_position = position;
    owner_supports->add_coaster_supports_changes();
    return true;
}

engine::IntrusivePointer<engine::RefObject> SupportFooterNodesPickObject::create_pick_memento(std::uint64_t index, std::uint64_t argument) {
    engine::IntrusivePointer<engine::RefObject> result;
    if (owner_supports == nullptr) {
        return result;
    }
    auto const& nodes = owner_supports->footer_nodes;
    if (index >= static_cast<std::uint64_t>(signed_low_word(nodes.size()))) {
        return result;
    }
    auto const* const node = supports_element(nodes, index);
    auto* const memento = begin_pick_memento<FooterNodePickMemento>(index, argument);
    memento->payload.position = node->footer_position;
    memento->payload.rotation = node->rotation;
    memento->payload.height_offset = node->height_offset;
    memento->payload.footer_type = node->footer_type;
    memento->payload.connection_style = node->connection_style;
    memento->payload.color_index = node->color_index;
    memento->payload.flags = static_cast<std::int32_t>(node->flags);
    result.reset(memento);
    return result;
}

bool SupportFooterNodesPickObject::restore_pick_memento(engine::RefObject* memento) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<FooterNodePickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (owner_supports == nullptr) {
        return false;
    }
    auto const& nodes = owner_supports->footer_nodes;
    if (restored->pick_index >= static_cast<std::uint64_t>(signed_low_word(nodes.size()))) {
        return false;
    }
    auto* const node = supports_element(nodes, restored->pick_index);
    node->set_position(restored->payload.position);
    node->set_rotation(restored->payload.rotation);
    node->set_height_offset(restored->payload.height_offset);
    if (node->footer_type != restored->payload.footer_type) {
        node->footer_type = restored->payload.footer_type;
        node->refresh_placed_frame();
    }
    if (node->connection_style != restored->payload.connection_style) {
        node->connection_style = restored->payload.connection_style;
        node->refresh_placed_frame();
    }
    node->color_index = restored->payload.color_index;
    node->flags = static_cast<SupportFlag>(restored->payload.flags);
    owner_supports->add_coaster_supports_changes();
    return true;
}

bool SupportFooterNodesPickObject::modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<FooterNodePickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (owner_supports == nullptr) {
        return false;
    }
    auto const index = restored->pick_index;
    if (index >= static_cast<std::uint64_t>(signed_low_word(owner_supports->footer_nodes.size()))) {
        return false;
    }
    if (is_translation_move_type(type)) {
        auto position = engine::translated(restored->payload.position, *delta);
        clamp_to_park_bounds(position);
        auto* const node = supports_element(owner_supports->footer_nodes, index);
        node->footer_position = position;
        node->update_placement();
        owner_supports->add_coaster_supports_changes();
        return true;
    }
    if (type != PickMoveType::rotate_y) {
        return false;
    }
    auto const wrapped = engine::wrap_radians(static_cast<double>(restored->payload.rotation) - delta->y, true);
    auto* const node = supports_element(owner_supports->footer_nodes, index);
    node->rotation = static_cast<float>(engine::wrap_radians(static_cast<double>(static_cast<float>(wrapped)), true));
    node->update_placement();
    owner_supports->add_coaster_supports_changes();
    return true;
}

engine::Matrix4x3rm<double> SupportFooterNodesPickObject::pick_frame(std::uint64_t index) const {
    auto result = engine::Matrix4x3rm<double>::identity();
    if (owner_supports == nullptr) {
        return result;
    }
    auto const& nodes = owner_supports->footer_nodes;
    if (index >= static_cast<std::uint64_t>(signed_low_word(nodes.size()))) {
        return result;
    }
    auto const* const node = supports_element(nodes, index);
    if (node == nullptr) {
        return result;
    }
    engine::convert<double, float>(node->frame, result);
    return result;
}

engine::IntrusivePointer<engine::RefObject> SupportBeamsPickObject::create_pick_memento(std::uint64_t index, std::uint64_t argument) {
    engine::IntrusivePointer<engine::RefObject> result;
    if (owner_supports == nullptr) {
        return result;
    }
    auto const& beams = owner_supports->beams;
    if (index >= static_cast<std::uint64_t>(signed_low_word(beams.size()))) {
        return result;
    }
    auto const* const beam = supports_element(beams, index);
    auto* const memento = begin_pick_memento<BeamPickMemento>(index, argument);
    memento->payload.type = beam->type;
    memento->payload.size = beam->size;
    memento->payload.color_index = beam->color_index;
    memento->payload.start_extension = beam->start_extension;
    memento->payload.end_extension = beam->end_extension;
    memento->payload.roll = beam->roll;
    memento->payload.offset = beam->offset;
    memento->payload.start_height_offset = beam->start_height_offset;
    memento->payload.end_height_offset = beam->end_height_offset;
    memento->payload.flags = static_cast<std::int32_t>(beam->flags);
    result.reset(memento);
    return result;
}

bool SupportBeamsPickObject::restore_pick_memento(engine::RefObject* memento) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<BeamPickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (owner_supports == nullptr) {
        return false;
    }
    auto const& beams = owner_supports->beams;
    if (restored->pick_index >= static_cast<std::uint64_t>(signed_low_word(beams.size()))) {
        return false;
    }
    auto* const beam = supports_element(beams, restored->pick_index);
    beam->type = restored->payload.type;
    beam->size = restored->payload.size;
    beam->color_index = restored->payload.color_index;
    beam->start_extension = restored->payload.start_extension;
    beam->end_extension = restored->payload.end_extension;
    beam->roll = restored->payload.roll;
    beam->offset = restored->payload.offset;
    beam->start_height_offset = restored->payload.start_height_offset;
    beam->end_height_offset = restored->payload.end_height_offset;
    beam->flags = static_cast<SupportFlag>(restored->payload.flags);
    owner_supports->add_coaster_supports_changes();
    return true;
}

bool SupportBeamsPickObject::modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<BeamPickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (type != PickMoveType::rotate_y) {
        return false;
    }
    if (owner_supports == nullptr) {
        return false;
    }
    auto const& beams = owner_supports->beams;
    if (restored->pick_index >= static_cast<std::uint64_t>(signed_low_word(beams.size()))) {
        return false;
    }
    auto* const beam = supports_element(beams, restored->pick_index);
    if ((beam->flags & SupportFlag::roll_mode) != SupportFlag::absolute_roll) {
        return false;
    }
    beam->roll = static_cast<float>(static_cast<double>(beam->roll) - delta->y);
    if (owner_supports->coaster == nullptr) {
        return false;
    }
    owner_supports->coaster->add_changes(SUPPORTS_CHANGES);
    return true;
}

engine::IntrusivePointer<engine::RefObject> SupportBeamNodesPickObject::create_pick_memento(std::uint64_t index, std::uint64_t argument) {
    engine::IntrusivePointer<engine::RefObject> result;
    if (beam == nullptr) {
        return result;
    }
    auto const size = beam->beam_nodes.size();
    if (index >= static_cast<std::uint64_t>(signed_low_word(size))) {
        return result;
    }
    auto const at = signed_low_word(index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), size);
    auto const* const node = beam->beam_nodes[at].get();
    auto* const memento = begin_pick_memento<BeamNodePickMemento>(index, argument);
    memento->payload.relative_position = node->relative_position;
    memento->payload.node_type = node->node_type;
    memento->payload.flags = static_cast<std::int32_t>(node->flags);
    result.reset(memento);
    return result;
}

bool SupportBeamNodesPickObject::restore_pick_memento(engine::RefObject* memento) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<BeamNodePickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (beam == nullptr) {
        return false;
    }
    auto const size = beam->beam_nodes.size();
    if (restored->pick_index >= static_cast<std::uint64_t>(signed_low_word(size))) {
        return false;
    }
    auto const at = signed_low_word(restored->pick_index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), size);
    auto* const node = beam->beam_nodes[at].get();
    node->relative_position = engine::unit_clamped(restored->payload.relative_position);
    if (node->owner_beam == nullptr) {
        node->node_type = restored->payload.node_type;
    } else {
        auto* const supports = node->owner_beam->owner_supports;
        if (supports != nullptr && supports->coaster != nullptr) {
            supports->coaster->add_changes(SUPPORTS_CHANGES);
            node->node_type = restored->payload.node_type;
            auto* const second_beam = node->owner_beam;
            if (second_beam != nullptr) {
                auto* const second_supports = second_beam->owner_supports;
                if (second_supports != nullptr && second_supports->coaster != nullptr) {
                    second_supports->coaster->add_changes(SUPPORTS_CHANGES);
                }
            }
        } else {
            node->node_type = restored->payload.node_type;
        }
    }
    node->flags = static_cast<SupportFlag>(restored->payload.flags);
    return true;
}

bool SupportBeamNodesPickObject::modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<BeamNodePickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (beam == nullptr) {
        return false;
    }
    if (type != PickMoveType::move_along_beam) {
        return false;
    }
    auto const size = beam->beam_nodes.size();
    if (restored->pick_index >= static_cast<std::uint64_t>(signed_low_word(size))) {
        return false;
    }
    auto const at = signed_low_word(restored->pick_index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), size);
    auto* const node = beam->beam_nodes[at].get();
    node->relative_position = engine::unit_clamped(restored->payload.relative_position);
    if (node->owner_beam != nullptr) {
        auto* const supports = node->owner_beam->owner_supports;
        if (supports != nullptr) {
            supports->add_coaster_supports_changes();
        }
    }
    auto const position = support_position(node);
    auto const point = engine::translated(position, *delta);
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    SupportBeamFrames frames;
    beam->end_positions(start, end, &frames, nullptr, nullptr);
    auto const direction = end - start;
    auto parameter = 0.0f;
    engine::squared_distance_to_segment(point, start, direction, parameter);
    node->relative_position = engine::unit_clamped(engine::unit_clamped(parameter));
    if (node->owner_beam != nullptr) {
        auto* const supports = node->owner_beam->owner_supports;
        if (supports != nullptr) {
            supports->add_coaster_supports_changes();
        }
    }
    return true;
}

}
