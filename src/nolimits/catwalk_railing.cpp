#include "nolimits/catwalk_railing.hpp"

#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/beam_node_type.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/segment_mesh.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cmath>

namespace nolimits {

namespace {
constexpr auto free_node_flags = static_cast<SupportFlag>(0x44000000);
constexpr auto beam_flag_bit_29 = static_cast<SupportFlag>(0x20000000);
}

void CatwalkRailingLine::add_point(engine::Matrix4x3rm<float> const& frame) {
    add_point_at(offset.x, frame);
}

void CatwalkRailingLine::add_point_at(float x, engine::Matrix4x3rm<float> const& frame) {
    engine::Vector3<float> const local = {x, offset.y, 0.0f};
    engine::Vector3<float> placed;
    engine::transform_point_matrix4x3rm_dispatched(frame, local, placed);
    points.push_back(placed);
}

void CatwalkRailingLine::subdivide(std::size_t index, std::uint32_t segment_count) {
    ASSERT(index < points.size());
    ASSERT(index > 0);
    if (segment_count < 2) {
        return;
    }
    auto const start = points[index - 1];
    auto const delta = points[index] - start;
    auto const length = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
    if (!(length >= 0x1p-22f)) {
        return;
    }
    auto const direction = delta * (1.0f / length);
    auto const step = length / static_cast<float>(segment_count);
    for (std::uint32_t part = 1; part != segment_count; ++part) {
        auto const position = static_cast<std::ptrdiff_t>(index + part - 1);
        points.insert(points.begin() + position, start + direction * (step * static_cast<float>(part)));
    }
}

void CatwalkRailingBuilder::build(CatwalkRailingFrames const& frames, bool transparent) const {
    auto const outer_x = static_cast<float>(catwalk->step_x + catwalk->step_width);
    auto const inner_x = static_cast<float>(catwalk->step_x);
    CatwalkRailingLine line = {.offset = {.x = -outer_x, .y = static_cast<float>(catwalk->step_y)}};
    line.add_point(frames.entry);
    line.add_point(frames.first_branch_near);
    line.add_point(frames.first_branch_far);
    add_handrail(line, engine::radians(180.0f));
    line.subdivide(1, 3);
    add_posts(line);

    line.points.clear();
    line.offset.x = -inner_x;
    line.add_point(frames.entry);
    line.add_point(frames.first_branch_near);
    line.add_point(frames.first_branch_far);
    add_handrail(line, 0.0f);

    line.points.clear();
    line.offset.x = outer_x;
    line.add_point(frames.entry);
    line.add_point(frames.second_branch_near);
    line.add_point(frames.second_branch_far);
    add_handrail(line, 0.0f);
    line.subdivide(1, 3);
    add_posts(line);

    line.points.clear();
    line.offset.x = inner_x;
    line.add_point(frames.entry);
    line.add_point(frames.second_branch_near);
    line.add_point(frames.second_branch_far);
    add_handrail(line, engine::radians(180.0f));

    line.points.clear();
    line.add_point_at(outer_x, frames.first_branch_far);
    line.add_point_at(outer_x, frames.first_branch_near);
    line.add_point_at(-outer_x, frames.second_branch_near);
    line.add_point_at(-outer_x, frames.second_branch_far);
    add_posts(line);
    add_handrail(line, engine::radians(180.0f));

    line.points.clear();
    line.add_point_at(inner_x, frames.first_branch_far);
    line.add_point_at(inner_x, frames.first_branch_near);
    line.add_point_at(-inner_x, frames.second_branch_near);
    line.add_point_at(-inner_x, frames.second_branch_far);
    add_handrail(line, 0.0f);

    add_floor(frames, transparent);
}

void CatwalkRailingBuilder::add_handrail(CatwalkRailingLine const& line, float roll) const {
    auto const beam_flags = support_flags_from_properties(0) | free_node_flags | SupportFlag::open_caps_for_lods;
    if (line.points.size() < 2) {
        return;
    }
    auto* const supports = intern->owner_coaster->supports.get();
    SupportNode* previous = nullptr;
    for (auto const& point : line.points) {
        auto node_flags = free_node_flags;
        SupportNode* const node = supports->add_free_support_node(point, &node_flags);
        if (previous != nullptr && node != nullptr) {
            auto flags = beam_flags;
            supports->add_beam(previous, node, 8, &flags, 0.0762f, 0.254f, roll, settings->handrails_color);
        }
        previous = node;
    }
}

void CatwalkRailingBuilder::pull_towards(engine::Vector3<float>& point, engine::Vector3<float> const& target, float distance) {
    auto const delta = target - point;
    auto const length = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
    if (!(length > distance)) {
        return;
    }
    point = point + delta * (1.0f / length) * distance;
}

void CatwalkRailingBuilder::add_posts(CatwalkRailingLine const& line) const {
    auto const properties = support_flags_from_properties(0);
    auto const strut_flags = properties | support_flags_from_lod(2) | beam_flag_bit_29 | free_node_flags | SupportFlag::open_caps_for_lods |
                             SupportFlag::open_start_cap | SupportFlag::open_end_cap | SupportFlag::absolute_roll;
    auto const link_flags = properties | support_flags_from_lod(4) | beam_flag_bit_29 | free_node_flags | SupportFlag::open_caps_for_lods |
                            SupportFlag::open_start_cap | SupportFlag::open_end_cap;
    auto const top_flags = properties | support_flags_from_lod(1) | beam_flag_bit_29 | free_node_flags | SupportFlag::open_caps_for_lods;
    auto points = line.points;
    if (points.size() < 2) {
        return;
    }
    pull_towards(points.front(), points[1], 0.024f);
    pull_towards(points.back(), points[points.size() - 2], 0.024f);
    auto* const supports = intern->owner_coaster->supports.get();
    auto const color = settings->handrails_color;
    constexpr std::array<float, 3> link_positions = {0.25f, 0.5f, 0.75f};
    std::array<SupportNode*, link_positions.size()> previous_links = {};
    SupportNode* previous_top = nullptr;
    for (std::size_t index = 0; index != points.size(); ++index) {
        auto lower = points[index];
        lower.y = static_cast<float>(static_cast<double>(lower.y) + 0.127);
        auto upper = lower;
        upper.y += 1.0f;
        auto node_flags = free_node_flags;
        SupportNode* const lower_node = supports->add_free_support_node(lower, &node_flags);
        node_flags = free_node_flags;
        SupportNode* const upper_node = supports->add_free_support_node(upper, &node_flags);
        auto flags = strut_flags;
        auto* const strut = supports->add_beam(lower_node, upper_node, 1, &flags, 0.04f, 0.0f, 0.0f, color);
        for (std::size_t link = 0; link != link_positions.size(); ++link) {
            auto const node_index = static_cast<std::size_t>(strut->add_beam_node(link_positions[link], BeamNodeType::standard_node));
            ASSERT_VECTOR_INDEX(node_index, strut->beam_nodes.size());
            SupportNode* const link_node = strut->beam_nodes[node_index].get();
            if (previous_links[link] != nullptr) {
                flags = link_flags;
                supports->add_beam(previous_links[link], link_node, 1, &flags, 0.03f, 0.0f, 0.0f, color);
            }
            previous_links[link] = link_node;
        }
        if (previous_top != nullptr) {
            flags = top_flags;
            auto* const top = supports->add_beam(previous_top, upper_node, 1, &flags, 0.05f, 0.0f, 0.0f, color);
            top->start_extension = index == 1 ? 0.024f : 0.0f;
            top->end_extension = index + 1 == points.size() ? 0.024f : 0.0f;
        }
        previous_top = upper_node;
    }
}

void CatwalkRailingBuilder::add_floor(CatwalkRailingFrames const& frames, bool transparent) const {
    auto const surface = transparent ? SteelCatwalkSurface::catwalk_c : SteelCatwalkSurface::catwalk_floor;
    SegmentQuadBatch batch(job_state, intern, table, nullptr, surface, settings, settings->catwalk_color, settings->catwalk_color, false, 100, false);
    auto const edge_x = static_cast<float>(catwalk->step_x + catwalk->step_width - 0.0381);
    auto const inner_x = static_cast<float>(catwalk->step_x);
    auto const floor_y = static_cast<float>(catwalk->step_y + 0.127 + static_cast<double>(0.0254f) * 0.5);
    auto const place = [floor_y](float x, engine::Matrix4x3rm<float> const& frame) {
        engine::Vector3<float> placed;
        engine::transform_point_matrix4x3rm_dispatched(frame, {x, floor_y, 0.0f}, placed);
        return placed;
    };
    auto const append_quad = [&batch](engine::Vector3<float> const& first, engine::Vector3<float> const& second, engine::Vector3<float> const& third,
                                      engine::Vector3<float> const& fourth) { batch.append_quad(&first, &second, &third, &fourth); };
    auto const& first_near = frames.first_branch_near;
    auto const& first_far = frames.first_branch_far;
    auto const& second_near = frames.second_branch_near;
    auto const& second_far = frames.second_branch_far;
    append_quad(place(-edge_x, first_near), place(-inner_x, first_near), place(-inner_x, first_far), place(-edge_x, first_far));
    append_quad(place(inner_x, first_near), place(edge_x, first_near), place(edge_x, first_far), place(inner_x, first_far));
    append_quad(place(-inner_x, first_near), place(inner_x, first_near), place(inner_x, first_far), place(-inner_x, first_far));
    append_quad(place(inner_x, second_near), place(edge_x, second_near), place(edge_x, second_far), place(inner_x, second_far));
    append_quad(place(-edge_x, second_near), place(-inner_x, second_near), place(-inner_x, second_far), place(-edge_x, second_far));
    append_quad(place(-inner_x, second_near), place(inner_x, second_near), place(inner_x, second_far), place(-inner_x, second_far));
    append_quad(place(-inner_x, first_near), place(inner_x, second_near), place(-inner_x, second_near), place(inner_x, first_near));
    append_quad(place(inner_x, first_near), place(-inner_x, second_near), place(-edge_x, second_near), place(edge_x, first_near));
    std::array<CatwalkRailingLine, 4> rows = {CatwalkRailingLine{.offset = {.x = -edge_x, .y = floor_y}},
                                              CatwalkRailingLine{.offset = {.x = -inner_x, .y = floor_y}},
                                              CatwalkRailingLine{.offset = {.x = inner_x, .y = floor_y}},
                                              CatwalkRailingLine{.offset = {.x = edge_x, .y = floor_y}}};
    for (auto& row : rows) {
        row.add_point(frames.entry);
    }
    rows[0].add_point(first_near);
    rows[1].add_point(first_near);
    rows[2].add_point(second_near);
    rows[3].add_point(second_near);
    constexpr std::uint32_t subdivision_count = 3;
    for (auto& row : rows) {
        ASSERT(row.points.size() == 2);
        row.subdivide(1, subdivision_count);
        ASSERT(row.points.size() == subdivision_count + 1);
    }
    for (std::size_t step = 0; step != subdivision_count; ++step) {
        for (std::size_t row = 0; row + 1 != rows.size(); ++row) {
            auto const& current = rows[row].points;
            auto const& next = rows[row + 1].points;
            batch.append_quad(&current[step + 1], &current[step], &next[step], &next[step + 1]);
        }
    }
    batch.flush();
}
}
