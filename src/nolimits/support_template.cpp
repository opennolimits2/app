#include "nolimits/support_template.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix.hpp"
#include "engine/runtime_exception.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/commands/add_beam_command.hpp"
#include "nolimits/commands/add_beam_node_command.hpp"
#include "nolimits/commands/add_footer_node_command.hpp"
#include "nolimits/commands/add_free_node_command.hpp"
#include "nolimits/commands/add_support_track_point_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/park.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_template_beam_item.hpp"
#include "nolimits/support_template_beam_node_item.hpp"
#include "nolimits/support_template_direct_node_item.hpp"
#include "nolimits/support_template_footer_node.hpp"
#include "nolimits/support_template_free_node_item.hpp"
#include "nolimits/support_template_item.hpp"
#include "nolimits/support_template_node_item.hpp"
#include "nolimits/support_template_rail_connector_item.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t RAIL_CONNECTOR_COUNT_LIMIT = 1;

constexpr std::uint32_t RAIL_PROPERTIES_LIMIT = 6;

struct SelectedSupports {
    std::vector<Support*> supports;
};
}

void SupportTemplate::add_missing_support(std::vector<Support*>& supports, Support* support) {
    if (std::find(supports.data(), supports.data() + supports.size(), support) != supports.data() + supports.size()) {
        return;
    }
    supports.push_back(support);
}

std::unique_ptr<SupportTemplateItem> SupportTemplate::create_footer_node_item(SupportFooterNode const* node) {
    auto item = std::make_unique<SupportTemplateFooterNode>();
    item->position = node->footer_position;
    item->base_angle = node->rotation;
    item->height_offset = node->height_offset;
    item->color = static_cast<std::int32_t>(node->color_index);
    item->base_style = node->footer_type;
    item->connection_style = node->connection_style;
    item->slot_bits = node->flags;
    item->index = -1;
    return item;
}

std::unique_ptr<SupportTemplateItem> SupportTemplate::create_free_node_item(SupportFreeNode const* node) {
    auto item = std::make_unique<SupportTemplateFreeNodeItem>();
    item->position = node->free_position;
    item->index = -1;
    item->slot_bits = node->flags;
    return item;
}

std::unique_ptr<SupportTemplateItem> SupportTemplate::create_beam_node_item(SupportBeamNode const* node, std::int32_t beam_item_index) {
    auto item = std::make_unique<SupportTemplateBeamNodeItem>();
    item->beam_item_index = beam_item_index;
    item->relative_position = node->relative_position;
    item->node_type = node->node_type;
    item->beam_index = -1;
    item->node_index = -1;
    return item;
}

std::unique_ptr<SupportTemplateItem> SupportTemplate::create_rail_connector_item(SupportRailConnector const* connector) {
    auto const* const point = connector->owner_point;
    ASSERT(point != nullptr);
    auto* const track = point->base_track;
    auto const coord = track->step_coord_from_vertex_span_position(point->vertex_span_position);
    engine::Matrix4x3rm<double> frame;
    track->matrix_at(TrackTrace::center, coord, true, frame);
    auto const yaw = std::atan2(-frame.rows[0][2], frame.rows[2][2]);
    auto item = std::make_unique<SupportTemplateRailConnectorItem>();
    item->position = {.x = static_cast<float>(point->position.x),
                      .y = static_cast<float>(point->position.y),
                      .z = static_cast<float>(point->position.z)};
    item->angle_offset = static_cast<float>(yaw);
    item->index = -1;
    item->color = static_cast<std::int32_t>(connector->color_index);
    item->size = connector->size;
    auto const flags = static_cast<std::uint32_t>(connector->flags);
    item->properties = static_cast<std::uint8_t>(((flags >> 4) & 0xff) < RAIL_PROPERTIES_LIMIT ? flags >> 4 : 1);
    item->kind = static_cast<std::uint32_t>(connector->kind);
    item->dims_tunnel = has_flag(connector->flags, SupportFlag::dims_tunnel);
    return item;
}

std::unique_ptr<SupportTemplateItem> SupportTemplate::create_beam_item(SupportBeam const* beam, Support* const* first, std::size_t index) {
    auto* const* const prefix_end = first + index;
    std::int32_t start_rail_index = 0;
    Support* const* start_found;
    if (auto const* const start_rail_node = beam->start_node->query_as_rail_node(); start_rail_node != nullptr) {
        auto const* const connector = start_rail_node->owner_rail_connector;
        start_found = std::find(first, prefix_end, const_cast<SupportRailConnector*>(connector));
        start_rail_index = connector->support_node_index(start_rail_node, false);
    } else {
        start_found = std::find(first, prefix_end, beam->start_node);
    }
    if (start_found == prefix_end) {
        engine::throw_runtime_exception("Dependent support not found (B)");
    }
    std::int32_t end_rail_index = 0;
    Support* const* end_found;
    if (auto const* const end_rail_node = beam->end_node->query_as_rail_node(); end_rail_node != nullptr) {
        auto const* const connector = end_rail_node->owner_rail_connector;
        end_found = std::find(first, prefix_end, const_cast<SupportRailConnector*>(connector));
        end_rail_index = connector->support_node_index(end_rail_node, false);
    } else {
        end_found = std::find(first, prefix_end, beam->end_node);
    }
    if (end_found == prefix_end) {
        engine::throw_runtime_exception("Dependent support not found (C)");
    }
    auto item = std::make_unique<SupportTemplateBeamItem>();
    item->start_item_index = static_cast<std::int32_t>(start_found - first);
    item->end_item_index = static_cast<std::int32_t>(end_found - first);
    item->start_rail_index = start_rail_index;
    item->end_rail_index = end_rail_index;
    item->beam_index = -1;
    item->node_counter = 0;
    item->type = beam->type;
    item->size = beam->size;
    item->roll = beam->roll;
    item->flags = beam->flags;
    item->color = static_cast<std::int32_t>(beam->color_index);
    item->offset = beam->offset;
    item->start_height_offset = beam->start_height_offset;
    item->end_height_offset = beam->end_height_offset;
    item->start_extension = beam->start_extension;
    item->end_extension = beam->end_extension;
    return item;
}

void SupportTemplate::sort_supports_by_dependency(std::vector<Support*>& supports) {
    for (;;) {
        auto const count = supports.size();
        for (std::size_t index = 0; index != count; ++index) {
            auto* const item = supports[index];
            auto const* const beam = item->query_as_beam();
            if (beam != nullptr) {
                add_missing_support(supports, beam->start_node->dependency_key());
                add_missing_support(supports, beam->end_node->dependency_key());
                continue;
            }
            auto const* const node = item->query_as_node();
            if (node == nullptr) {
                continue;
            }
            auto const* const beam_node = node->query_as_beam_node();
            if (beam_node == nullptr) {
                continue;
            }
            add_missing_support(supports, beam_node->owner_beam);
        }
        if (count >= supports.size()) {
            break;
        }
    }
    Supports::order_by_dependency(supports);
    if (supports.size() < 2) {
        return;
    }
    auto const total = supports.size();
    for (std::size_t index = 1; index != total; ++index) {
        auto const* const connector = supports[index]->query_as_rail_connector();
        if (connector == nullptr) {
            continue;
        }
        supports.erase(supports.begin() + static_cast<std::ptrdiff_t>(index));
        Support* const moved = const_cast<SupportRailConnector*>(connector);
        supports.insert(supports.begin(), moved);
    }
}

SupportTemplate::~SupportTemplate() {
    items.clear();
    type = SupportTemplateType::none;
    origin_x = 0.0f;
    free_node_origin_y = 0.0f;
    origin_z = 0.0f;
    footer_origin_y = 0.0f;
}

void SupportTemplate::build_from_selected_supports(Supports* supports) {
    SelectedSupports selected;
    items.clear();
    type = SupportTemplateType::none;
    origin_x = 0.0f;
    free_node_origin_y = 0.0f;
    origin_z = 0.0f;
    footer_origin_y = 0.0f;
    supports->collect_selected_nodes(selected.supports);
    supports->collect_selected_beam_nodes(selected.supports);
    supports->coaster->collect_selected_rail_connectors(selected.supports);
    sort_supports_by_dependency(selected.supports);
    auto const required = selected.supports.size();
    items.resize(required);
    std::int32_t rail_connector_count = 0;
    std::int32_t footer_node_count = 0;
    for (std::size_t index = 0; index != required; ++index) {
        auto* const support = selected.supports[index];
        std::unique_ptr<SupportTemplateItem> created;
        if (auto const* const node = support->query_as_node(); node != nullptr) {
            if (auto const* const footer = node->query_as_footer_node(); footer != nullptr) {
                created = create_footer_node_item(footer);
                ++footer_node_count;
            } else if (auto const* const free = node->query_as_free_node(); free != nullptr) {
                created = create_free_node_item(free);
            } else {
                auto const* const beam_node = node->query_as_beam_node();
                if (beam_node == nullptr) {
                    engine::throw_runtime_exception("Unknown support type detected");
                }
                auto* const* const first = selected.supports.data();
                auto* const* const prefix_end = first + index;
                auto* const* const found = std::find(first, prefix_end, beam_node->owner_beam);
                if (found == prefix_end) {
                    engine::throw_runtime_exception("Dependent support not found (A)");
                }
                created = create_beam_node_item(beam_node, static_cast<std::int32_t>(found - selected.supports.data()));
            }
        } else if (auto const* const beam = support->query_as_beam(); beam != nullptr) {
            created = create_beam_item(beam, selected.supports.data(), index);
        } else {
            auto const* const connector = support->query_as_rail_connector();
            if (connector == nullptr) {
                engine::throw_runtime_exception("Unknown support type detected");
            }
            created = create_rail_connector_item(connector);
            ++rail_connector_count;
        }
        items[index] = std::move(created);
    }
    if (rail_connector_count > RAIL_CONNECTOR_COUNT_LIMIT) {
        engine::log_warning("Only up to one rail-connector per template allowed\n");
        items.clear();
        type = SupportTemplateType::none;
        origin_x = 0.0f;
        free_node_origin_y = 0.0f;
        origin_z = 0.0f;
        footer_origin_y = 0.0f;
        return;
    }
    if (items.empty()) {
        return;
    }
    engine::Vector3<float> minimum;
    engine::Vector3<float> maximum;
    bool first_position = true;
    for (auto const& item : items) {
        engine::Vector3<float> const* point;
        if (auto* const node_item = item->as_node_item(); node_item != nullptr) {
            auto* const direct = node_item->as_direct_node_item();
            if (direct == nullptr) {
                continue;
            }
            point = &direct->position;
        } else {
            auto* const connector_item = item->as_rail_connector_item();
            if (connector_item == nullptr) {
                continue;
            }
            point = &connector_item->position;
        }
        if (first_position) {
            first_position = false;
            minimum = *point;
            maximum = *point;
            continue;
        }
        minimum.z = point->z < minimum.z ? point->z : minimum.z;
        minimum.x = minimum.x > point->x ? point->x : minimum.x;
        minimum.y = minimum.y > point->y ? point->y : minimum.y;
        maximum.x = maximum.x < point->x ? point->x : maximum.x;
        maximum.y = maximum.y < point->y ? point->y : maximum.y;
        maximum.z = maximum.z < point->z ? point->z : maximum.z;
    }
    engine::AxisAlignedBoundingBox bounds;
    bounds.set_from_minimum_and_maximum(minimum, maximum);
    origin_x = bounds.center.x;
    free_node_origin_y = bounds.center.y;
    origin_z = bounds.center.z;
    if (rail_connector_count != 0) {
        type = SupportTemplateType::rail_connector;
        auto* const rail_item = items[0]->as_rail_connector_item();
        ASSERT(rail_item != nullptr);
        engine::Matrix4x3rm<float> matrix;
        matrix.set_rotation_around_y(rail_item->angle_offset);
        matrix.translate_locally(-rail_item->position.x, -rail_item->position.y, -rail_item->position.z);
        for (auto const& item : items) {
            auto* const direct = item->as_direct_node_item();
            if (direct == nullptr) {
                continue;
            }
            engine::Vector3<float> const point = direct->position;
            engine::Vector3<float> transformed;
            engine::transform_point_matrix4x3rm_dispatched(matrix, point, transformed);
            direct->position = transformed;
        }
        return;
    }
    if (footer_node_count == 0) {
        type = SupportTemplateType::free_node;
        for (auto const& item : items) {
            auto* const direct = item->as_direct_node_item();
            if (direct == nullptr) {
                continue;
            }
            auto const z = direct->position.z - bounds.center.z;
            auto const x = direct->position.x - bounds.center.x;
            auto const y = direct->position.y - bounds.center.y;
            direct->position = {.x = x, .y = y, .z = z};
        }
        return;
    }
    type = SupportTemplateType::footer;
    double height_sum = 0;
    double ground_sum = 0;
    std::uint64_t footer_count = 0;
    for (auto const& item : items) {
        auto* const footer = item->as_footer_node_item();
        if (footer == nullptr) {
            continue;
        }
        height_sum += static_cast<double>(footer->position.y);
        ground_sum += static_cast<double>(footer->position.y - footer->height_offset);
        ++footer_count;
    }
    if (footer_count != 0) {
        height_sum /= static_cast<double>(footer_count);
        ground_sum /= static_cast<double>(footer_count);
    }
    footer_origin_y = static_cast<float>(ground_sum);
    auto const average_height = static_cast<float>(height_sum);
    for (auto const& item : items) {
        auto* const direct = item->as_direct_node_item();
        if (direct == nullptr) {
            continue;
        }
        auto const z = direct->position.z - bounds.center.z;
        auto const x = direct->position.x - bounds.center.x;
        auto const y = direct->position.y - average_height;
        direct->position = {.x = x, .y = y, .z = z};
    }
}

namespace {
constexpr std::int32_t NO_TRACK_INDEX = -1;

constexpr double NO_STEP_COORD = -1.0;

struct TemplatePlacement {
    SupportTemplate const* support_template = nullptr;
    Editor* editor = nullptr;
    Park* park = nullptr;
    NLCoaster* coaster = nullptr;
    std::int32_t track_index = 0;
    bool select_placed = false;
    double step_coord = 0;
    std::int32_t coaster_index = 0;
    engine::JobState job;
    engine::Matrix4x3rm<float> matrix;
    float angle = 0;
    float angle_offset = 0;
    std::uint32_t free_node_count = 0;
    std::uint32_t beam_count = 0;
    std::uint32_t footer_node_count = 0;
    std::uint32_t rail_node_count = 0;

    SupportTemplateItem* item_at(std::int64_t index) const {
        return support_template->items[index].get();
    }

    void execute(engine::IntrusivePointer<NLCommand> const& command) {
        editor->execute_command(&job, command.get());
    }

    void place_free_node(SupportTemplateFreeNodeItem* free_node) {
        free_node->index = static_cast<std::int32_t>(free_node_count);
        engine::Vector3<float> world;
        engine::transform_point_matrix4x3rm_dispatched(matrix, free_node->position, world);
        engine::Vector3<float> const position = world;
        SupportFlag const slot_bits = free_node->slot_bits;
        auto const command = AddFreeNodeCommand::create(park, coaster_index, &position, &slot_bits, select_placed);
        execute(command);
        ++free_node_count;
    }

    void place_beam_node(std::int64_t item_index, SupportTemplateBeamNodeItem* beam_node) {
        std::int64_t const target_index = beam_node->beam_item_index;
        ASSERT(target_index >= 0 && item_index > target_index);
        auto* const target = item_at(target_index)->as_beam_item();
        ASSERT(target != nullptr);
        SupportHandle const handle = {.type = SupportHandleType::beam, .index = target->beam_index, .sub_index = 0, .rail_index = 0};
        beam_node->beam_index = target->beam_index;
        beam_node->node_index = target->node_counter;
        target->node_counter = target->node_counter + 1;
        auto const command = AddBeamNodeCommand::create(park, coaster_index, &handle, beam_node->relative_position, beam_node->node_type);
        execute(command);
    }

    void place_footer_node(SupportTemplateFooterNode* footer_node) {
        footer_node->index = static_cast<std::int32_t>(footer_node_count);
        engine::Vector3<float> world;
        engine::transform_point_matrix4x3rm_dispatched(matrix, footer_node->position, world);
        engine::Vector3<float> const position = world;
        float const difference = footer_node->base_angle - angle_offset;
        float const rotation_sum = angle + difference;
        auto const rotation = static_cast<float>(engine::wrap_radians(static_cast<double>(rotation_sum), true));
        SupportFlag const slot_bits = footer_node->slot_bits;
        auto const command = AddFooterNodeCommand::create(park, coaster_index, &position, rotation, footer_node->height_offset, footer_node->base_style,
                                                            footer_node->connection_style, footer_node->color, &slot_bits, select_placed);
        execute(command);
        ++footer_node_count;
    }

    SupportHandle resolve_reference(std::int64_t item_index, std::int64_t reference_index, std::int32_t rail_index) {
        ASSERT(reference_index >= 0 && item_index > reference_index);
        auto* const referenced = item_at(reference_index);
        auto* const node_item = referenced->as_node_item();
        if (node_item == nullptr) {
            auto* const rail_connector = referenced->as_rail_connector_item();
            ASSERT(rail_connector != nullptr);
            return {.type = SupportHandleType::rail_node, .index = track_index, .sub_index = rail_connector->index, .rail_index = rail_index};
        }
        if (auto* const free_node = node_item->as_free_node_item(); free_node != nullptr) {
            return {.type = SupportHandleType::free_node, .index = free_node->index, .sub_index = 0, .rail_index = 0};
        }
        if (auto* const beam_node = node_item->as_beam_node_item(); beam_node != nullptr) {
            return {.type = SupportHandleType::beam_node, .index = beam_node->beam_index, .sub_index = beam_node->node_index, .rail_index = 0};
        }
        auto* const footer_node = node_item->as_footer_node_item();
        if (footer_node == nullptr) {
            engine::throw_runtime_exception("Support type not implemented yet (B)");
        }
        return {.type = SupportHandleType::footer_node, .index = footer_node->index, .sub_index = 0, .rail_index = 0};
    }

    void place_beam(std::int64_t item_index, SupportTemplateBeamItem* beam_item) {
        std::int64_t const start_index = beam_item->start_item_index;
        auto const start = resolve_reference(item_index, start_index, beam_item->start_rail_index);
        std::int64_t const end_index = beam_item->end_item_index;
        auto const end = resolve_reference(item_index, end_index, beam_item->end_rail_index);
        beam_item->beam_index = static_cast<std::int32_t>(beam_count);
        beam_item->node_counter = 0;
        auto roll = beam_item->roll;
        if ((beam_item->flags & SupportFlag::roll_mode) == SupportFlag::absolute_roll) {
            float const difference = roll - angle_offset;
            float const roll_sum = angle + difference;
            roll = static_cast<float>(engine::wrap_radians(static_cast<double>(roll_sum), true));
        }
        SupportBeamParameters parameters;
        parameters.color = -1;
        parameters.start = start;
        parameters.end = end;
        parameters.type = beam_item->type;
        parameters.size = beam_item->size;
        parameters.flags = beam_item->flags;
        parameters.color = beam_item->color;
        parameters.rotation = roll;
        parameters.start_extension = beam_item->start_extension;
        parameters.end_extension = beam_item->end_extension;
        parameters.beam_offset = beam_item->offset.x;
        parameters.start_height_offset = beam_item->start_height_offset;
        parameters.end_height_offset = beam_item->end_height_offset;
        auto const command = AddBeamCommand::create(park, coaster_index, &parameters, true, select_placed);
        execute(command);
        ++beam_count;
    }

    void place_rail_connector(std::int64_t item_index, SupportTemplateRailConnectorItem* rail_connector) {
        rail_connector->index = static_cast<std::int32_t>(rail_node_count);
        {
            engine::FilePath path;
            auto const command = AddSupportTrackPointCommand::create(park, coaster_index, track_index, step_coord, rail_connector->size,
                                                                       rail_connector->kind, rail_connector->properties,
                                                                       static_cast<std::uint32_t>(rail_connector->color), rail_connector->dims_tunnel, &path,
                                                                       nullptr);
            execute(command);
        }
        ASSERT(item_index == 0);
        auto* const track = coaster->custom_track_at(track_index);
        auto const offset = rail_connector->angle_offset;
        auto const* const track_point = track->support_track_point(rail_connector->index);
        auto const position = track_point->position;
        auto const coord = track->step_coord_from_vertex_span_position(step_coord);
        track->single_precision_frame_at(TrackTrace::center, true, &matrix, coord);
        auto const yaw = std::atan2(-matrix.rows[0][2], matrix.rows[2][2]);
        angle = yaw;
        matrix.set_rotation_around_y(-yaw);
        ++rail_node_count;
        angle_offset = offset;
        matrix.rows[0][3] = static_cast<float>(position.x);
        matrix.rows[1][3] = static_cast<float>(position.y);
        matrix.rows[2][3] = static_cast<float>(position.z);
    }

    void place_item(std::int64_t item_index) {
        auto* const item = item_at(item_index);
        auto* const node_item = item->as_node_item();
        if (node_item == nullptr) {
            if (auto* const beam_item = item->as_beam_item(); beam_item != nullptr) {
                place_beam(item_index, beam_item);
                return;
            }
            auto* const rail_connector = item->as_rail_connector_item();
            if (rail_connector == nullptr) {
                engine::throw_runtime_exception("Unknown support type");
            }
            place_rail_connector(item_index, rail_connector);
            return;
        }
        if (auto* const free_node = node_item->as_free_node_item(); free_node != nullptr) {
            place_free_node(free_node);
            return;
        }
        if (auto* const beam_node = node_item->as_beam_node_item(); beam_node != nullptr) {
            place_beam_node(item_index, beam_node);
            return;
        }
        auto* const footer_node = node_item->as_footer_node_item();
        if (footer_node == nullptr) {
            engine::throw_runtime_exception("Support type not implemented yet (A)");
        }
        place_footer_node(footer_node);
    }
};
}

void SupportTemplate::place(Editor* editor, Park* park, NLCoaster* coaster, engine::Vector3<float> const* position, std::int32_t track_index,
                              bool select_placed, double step_coord) const {
    TemplatePlacement placement;
    placement.matrix = {.rows = {{{1.0f, 0.0f, 0.0f, position->x}, {0.0f, 1.0f, 0.0f, position->y}, {0.0f, 0.0f, 1.0f, position->z}}}};
    placement.support_template = this;
    placement.editor = editor;
    placement.park = park;
    placement.coaster = coaster;
    placement.track_index = track_index;
    placement.select_placed = select_placed;
    placement.step_coord = step_coord;
    for (auto const& item : items) {
        item->reset_indices();
    }
    ASSERT(editor->park.get() == park);
    editor->begin_command_group(&placement.job);
    placement.coaster_index = park->coaster_index(coaster);
    auto* const supports = coaster->supports.get();
    placement.free_node_count = static_cast<std::uint32_t>(supports->free_nodes.size());
    placement.beam_count = static_cast<std::uint32_t>(supports->beams.size());
    placement.footer_node_count = static_cast<std::uint32_t>(supports->footer_nodes.size());
    if (track_index != -1) {
        placement.rail_node_count = static_cast<std::uint32_t>(coaster->custom_track_at(track_index)->support_track_point_count());
    }
    auto const item_count = static_cast<std::uint64_t>(items.size());
    for (std::uint64_t item_index = 0; item_index != item_count; ++item_index) {
        placement.place_item(static_cast<std::int64_t>(item_index));
    }
    editor->end_command_group(&placement.job, "Paste Support Template");
}

void SupportTemplate::place_on_track(Editor* editor, Park* park, NLCoaster* coaster, std::int32_t track_index, double vertex_span_position,
                                       bool select_placed) const {
    if (type != SupportTemplateType::rail_connector) {
        return;
    }
    if (items.empty()) {
        return;
    }
    auto* const track = coaster->custom_track_at(track_index);
    auto const coord = track->step_coord_from_vertex_span_position(vertex_span_position);
    engine::Matrix4x3rm<double> frame;
    track->matrix_at(TrackTrace::center, coord, true, frame);
    auto const translation = frame.translation();
    engine::Vector3<float> const position = {
        .x = static_cast<float>(translation.x), .y = static_cast<float>(translation.y), .z = static_cast<float>(translation.z)};
    place(editor, park, coaster, &position, track_index, select_placed, vertex_span_position);
}

void SupportTemplate::place_free_node(Editor* editor, Park* park, NLCoaster* coaster, engine::Vector3<float> const* position, bool select_placed) const {
    if (type != SupportTemplateType::free_node) {
        return;
    }
    if (items.empty()) {
        return;
    }
    place(editor, park, coaster, position, NO_TRACK_INDEX, select_placed, NO_STEP_COORD);
}

void SupportTemplate::place_footer(Editor* editor, Park* park, NLCoaster* coaster, engine::Vector3<float> const* position, bool select_placed) const {
    if (type != SupportTemplateType::footer) {
        return;
    }
    if (items.empty()) {
        return;
    }
    double sum = 0.0;
    std::uint64_t count = 0;
    for (auto const& item : items) {
        auto* const node_item = item->as_node_item();
        if (node_item == nullptr) {
            continue;
        }
        auto* const node = node_item->as_footer_node_item();
        if (node == nullptr) {
            continue;
        }
        sum = sum + static_cast<double>(node->height_offset);
        ++count;
    }
    if (count != 0) {
        sum = sum / static_cast<double>(count);
    }
    engine::Vector3<float> shifted = *position;
    shifted.y = static_cast<float>(sum + static_cast<double>(shifted.y));
    place(editor, park, coaster, &shifted, NO_TRACK_INDEX, select_placed, NO_STEP_COORD);
}
}
