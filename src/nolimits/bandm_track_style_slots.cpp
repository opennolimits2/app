#include "nolimits/band_m_dive_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shared_resource_class.hpp"
#include "nolimits/band_m_track_style.hpp"
#include "nolimits/band_m_wing_track_style.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_styles.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace nolimits {
namespace {

std::int32_t clamped_slot(std::int32_t requested) {
    return std::clamp(requested, BandMTrackStyle::STANDARD_BOX_SLOT, BandMTrackStyle::DEFAULT_SLOT);
}

engine::Vector2<float> const*rail_position_in(std::array<engine::Vector2<float>, 3> const& rail_points, std::uint32_t index) {
    if (index > 2) {
        return nullptr;
    }
    return &rail_points[index];
}

std::int32_t chain_or_default_slot(NLSection const* section) {
    return section->is_chain_lift() ? BandMTrackStyle::CHAIN_LIFT_SLOT : BandMTrackStyle::DEFAULT_SLOT;
}
}

engine::Vector2<float> const*BandMTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_in(rail_points, index);
}

engine::Vector2<float> const*BandMDiveTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_in(rail_points, index);
}

std::int32_t BandMTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const* const section = segment->section;
    auto const* const special_track = segment->track()->special_track();
    if (special_track != nullptr) {
        return chain_or_default_slot(section);
    }
    auto const& settings = section->settings;
    switch (settings.type) {
    case SectionType::track:
        return clamped_slot(requested);
    case SectionType::lift:
        return chain_or_default_slot(section);
    case SectionType::transport:
        if (settings.transport_type != TransportType::hidden) {
            return chain_or_default_slot(section);
        }
        return clamped_slot(requested);
    case SectionType::station:
    case SectionType::brake:
        if (settings.brake_type != BrakeType::hidden) {
            return chain_or_default_slot(section);
        }
        [[fallthrough]];
    case SectionType::storage:
        if (settings.transport_enabled && settings.transport_type != TransportType::hidden) {
            return chain_or_default_slot(section);
        }
        return clamped_slot(requested);
    }
    return chain_or_default_slot(section);
}

std::int32_t BandMDiveTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const* const special_track = segment->track()->special_track();
    auto const* const section = segment->section;
    auto brakes = true;
    if (!section->has_friction_brakes()) {
        brakes = section->has_magnetic_brakes();
    }
    if (section->has_friction_tires()) {
        return DEFAULT_SLOT;
    }
    auto const linear_motors = section->has_linear_motors();
    if (special_track != nullptr || brakes || linear_motors) {
        return DEFAULT_SLOT;
    }
    return clamped_slot(requested);
}

char const* band_m_pattern_texture_resource_class() {
    static engine::SharedResourceClass const resource_class;
    return resource_class.name.data();
}

namespace {
constexpr std::array<std::uint32_t, 4> TIE_VARIANT_TABLE = {1, 2, 0, 1};

std::uint32_t tie_variant(std::uint8_t option) {
    auto const index = static_cast<std::uint32_t>(option) - 4;
    if (index > 3) {
        return 0;
    }
    return TIE_VARIANT_TABLE[index];
}

std::uint32_t smaller_tie_variant(std::uint8_t first_kind, std::uint8_t second_kind) {
    auto const first = tie_variant(first_kind);
    auto const second = tie_variant(second_kind);
    return first < second ? first : second;
}

using TextureProjection = std::array<std::array<float, 4>, 2>;

constexpr TextureProjection LOWERED_TIE_PROJECTION = {{{0.0f, 1.52f, 0.0f, 1.775f}, {}}};
constexpr TextureProjection LARGEST_TIE_PROJECTION = {{{0.0f, 0.626f, 0.0f, 0.985f}, {}}};
constexpr TextureProjection LARGER_TIE_PROJECTION = {{{0.0f, 1.0f, 0.0f, 1.071f}, {}}};
constexpr TextureProjection STANDARD_TIE_PROJECTION = {{{0.0f, 1.51f, 0.0f, 1.165f}, {}}};
constexpr TextureProjection MIDDLE_TIE_PROJECTION = {{{0.0f, 0.0f, 0.0f, 1.0f}, {}}};
}

void BandMTrackStyle::build_cross_ties(TrackMeshContext const* context, bool at_start, bool at_end, bool skips_start_bolts,
                                         bool skips_end_bolts, bool lowered, bool lift, bool lift_every_step, bool odd_step,
                                         CrossTieParams const* options) const {
    auto const previous_kind = options->previous_kind;
    auto const current_kind = options->current_kind;
    auto const next_kind = options->next_kind;
    auto* const builder = context->builder;
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    if (core.inverted) {
        builder->push_matrix();
        builder->rotate_around_z(engine::radians(180.0f));
    }
    auto const place_tie = [&](TextureProjection const& projection, char const* path_text) {
        builder->projects_texture_coordinates = true;
        builder->texture_projection = projection;
        {
            engine::FilePath const path(path_text);
            ModelPlacementParameters const parameters;
            place_model(context, &path, &parameters);
        }
        builder->projects_texture_coordinates = false;
        builder->texture_projection = {};
    };
    if (at_start) {
        auto bolt_variant = TieBoltVariant::lowered;
        if (lowered) {
            place_tie(LOWERED_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_lowered_start_best.lwo");
        } else {
            auto const variant = smaller_tie_variant(previous_kind, current_kind);
            if (variant == 2) {
                place_tie(LARGEST_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_largest_start_best.lwo");
                bolt_variant = TieBoltVariant::largest;
            } else if (variant == 1) {
                place_tie(LARGER_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_larger_start_best.lwo");
                bolt_variant = TieBoltVariant::larger;
            } else {
                place_tie(STANDARD_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_start_best.lwo");
                bolt_variant = TieBoltVariant::standard;
            }
        }
        if (!skips_start_bolts) {
            mutable_context->place_band_m_tie_bolts(1, bolt_variant);
        }
    } else if (at_end) {
        auto bolt_variant = TieBoltVariant::lowered;
        if (lowered) {
            place_tie(LOWERED_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_lowered_end_best.lwo");
        } else {
            auto const variant = smaller_tie_variant(next_kind, current_kind);
            if (variant == 2) {
                place_tie(LARGEST_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_largest_end_best.lwo");
                bolt_variant = TieBoltVariant::largest;
            } else if (variant == 1) {
                place_tie(LARGER_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_larger_end_best.lwo");
                bolt_variant = TieBoltVariant::larger;
            } else {
                place_tie(STANDARD_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_end_best.lwo");
                bolt_variant = TieBoltVariant::standard;
            }
        }
        if (!skips_end_bolts) {
            mutable_context->place_band_m_tie_bolts(0, bolt_variant);
        }
    } else if (lowered) {
        place_tie(LOWERED_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_lowered_best.lwo");
    } else if (lift) {
        if (lift_every_step || odd_step) {
            place_tie(MIDDLE_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_lift_best.lwo");
        } else {
            place_tie(MIDDLE_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_lift_odd_best.lwo");
        }
    } else if (context->level == TrackMeshLevel::highest) {
        place_tie(MIDDLE_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_standard_best.lwo");
    } else {
        place_tie(MIDDLE_TIE_PROJECTION, "base:data/coasterstyles/bandm/bmtie_standard_good.lwo");
    }
    if (core.inverted) {
        builder->pop_matrix();
    }
}

std::int32_t BandMWingTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const* const section = segment->section;
    auto const* const special_track = segment->track()->special_track();
    auto const chain_or_default = [&] { return section->is_chain_lift() ? WING_CHAIN_LIFT_SLOT : DEFAULT_SLOT; };
    if (special_track != nullptr) {
        if (section->is_chain_lift()) {
            return WING_CHAIN_LIFT_SLOT;
        }
        auto const* const switch_track = special_track->as_switch_track();
        if (switch_track == nullptr) {
            return DEFAULT_SLOT;
        }
        return switch_track->motion == SwitchMotion::shift ? STANDARD_BOX_SLOT : DEFAULT_SLOT;
    }
    auto const& settings = section->settings;
    switch (settings.type) {
    case SectionType::track:
        return clamped_slot(requested);
    case SectionType::lift:
        return chain_or_default();
    case SectionType::transport:
        if (settings.transport_type != TransportType::hidden) {
            return chain_or_default();
        }
        return clamped_slot(requested);
    case SectionType::station:
    case SectionType::brake:
        if (settings.brake_type != BrakeType::hidden) {
            return chain_or_default();
        }
        [[fallthrough]];
    case SectionType::storage:
        if (settings.transport_enabled && settings.transport_type != TransportType::hidden) {
            return chain_or_default();
        }
        return clamped_slot(requested);
    }
    return chain_or_default();
}

namespace {
constexpr TextureProjection DIVE_LOWERED_PROJECTION = {
    {{0.0f, 1.04f, 0.0f, 1.26f}, {}}};
constexpr TextureProjection DIVE_LARGE_PROJECTION = {{{0.0f, 0.71f, 0.0f, 1.05f}, {}}};
constexpr TextureProjection DIVE_MEDIUM_PROJECTION = {{{0.0f, 0.85f, 0.0f, 1.08f}, {}}};
constexpr TextureProjection DIVE_STANDARD_PROJECTION = {
    {{0.0f, 1.04f, 0.0f, 1.13f}, {}}};
}

void BandMDiveTrackStyle::build_cross_ties(TrackMeshContext const* context, bool at_start, bool at_end, bool skips_start_bolts,
                                             bool skips_end_bolts, bool lowered, bool, bool, bool odd_step,
                                             CrossTieParams const* options) const {
    auto const previous_kind = options->previous_kind;
    auto const current_kind = options->current_kind;
    auto const next_kind = options->next_kind;
    auto* const builder = context->builder;
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const place_tie = [&](TextureProjection const& projection, char const* path_text) {
        builder->projects_texture_coordinates = true;
        builder->texture_projection = projection;
        {
            engine::FilePath const path(path_text);
            ModelPlacementParameters const parameters;
            place_model(context, &path, &parameters);
        }
        builder->projects_texture_coordinates = false;
        builder->texture_projection = {};
    };
    if (at_start) {
        auto bolt_variant = TieBoltVariant::lowered;
        if (lowered) {
            place_tie(DIVE_LOWERED_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_lowered_start_best.lwo");
        } else {
            auto const variant = smaller_tie_variant(previous_kind, current_kind);
            if (variant == 2) {
                place_tie(DIVE_LARGE_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_large_start_best.lwo");
                bolt_variant = TieBoltVariant::largest;
            } else if (variant == 1) {
                place_tie(DIVE_MEDIUM_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_medium_start_best.lwo");
                bolt_variant = TieBoltVariant::larger;
            } else {
                place_tie(DIVE_STANDARD_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_start_best.lwo");
                bolt_variant = TieBoltVariant::standard;
            }
        }
        if (!skips_start_bolts) {
            mutable_context->place_dive_tie_bolts(1, bolt_variant);
        }
        return;
    }
    if (at_end) {
        auto bolt_variant = TieBoltVariant::lowered;
        if (lowered) {
            place_tie(DIVE_LOWERED_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_lowered_end_best.lwo");
        } else {
            auto const variant = smaller_tie_variant(next_kind, current_kind);
            if (variant == 2) {
                place_tie(DIVE_LARGE_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_large_end_best.lwo");
                bolt_variant = TieBoltVariant::largest;
            } else if (variant == 1) {
                place_tie(DIVE_MEDIUM_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_medium_end_best.lwo");
                bolt_variant = TieBoltVariant::larger;
            } else {
                place_tie(DIVE_STANDARD_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_end_best.lwo");
                bolt_variant = TieBoltVariant::standard;
            }
        }
        if (!skips_end_bolts) {
            mutable_context->place_dive_tie_bolts(0, bolt_variant);
        }
        return;
    }
    if (lowered) {
        place_tie(DIVE_LOWERED_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_lowered_best.lwo");
        return;
    }
    if (!options->chain_lift) {
        place_tie(MIDDLE_TIE_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_standard_best.lwo");
        return;
    }
    if (odd_step) {
        place_tie(MIDDLE_TIE_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_lift_odd_best.glb");
        return;
    }
    place_tie(MIDDLE_TIE_PROJECTION, "base:data/coasterstyles/divecoaster/bmdivetie_lift_best.glb");
}
}
