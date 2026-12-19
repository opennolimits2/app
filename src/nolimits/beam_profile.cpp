#include "nolimits/beam_profile.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace nolimits {
namespace {

struct ProfileSearch {
    BeamType type = BeamType::none;
    float best_distance = std::numeric_limits<float>::max();
    std::int32_t best_index = -1;
    std::int32_t custom_index = -1;

    bool matches(BeamProfile const& profile) const {
        return profile.type == type;
    }

    void consider(std::size_t index, float distance) {
        if (distance < best_distance || best_index == -1) {
            best_distance = distance;
            best_index = static_cast<std::int32_t>(index);
        }
    }

    void consider_first(std::size_t index) {
        if (best_distance > 0.0f || best_index == -1) {
            best_distance = 0;
            best_index = static_cast<std::int32_t>(index);
        }
    }

    void remember_custom(std::size_t index) {
        switch (index) {
        case 10:
        case 14:
        case 15:
        case 18:
        case 20:
        case 23:
        case 29:
        case 31:
        case 32:
            custom_index = static_cast<std::int32_t>(index);
            break;
        default:
            break;
        }
    }
};
}

std::int32_t snap_beam_profile(BeamType type, float width, float height, bool keeps_size, engine::Vector2<float>* size) {
    static constexpr BeamProfiles PROFILES = {{
        {.name = "Pipe 8\" (O.D.=8.625\")", .type = BeamType::pipe, .width = 0.219075f},
        {.name = "Pipe 10\" (O.D.=10.750\")", .type = BeamType::pipe, .width = 0.27305f},
        {.name = "Pipe 12\" (O.D.=12.750\")", .type = BeamType::pipe, .width = 0.32385f},
        {.name = "Pipe 16\"", .type = BeamType::pipe, .width = 0.4064f},
        {.name = "Pipe 20\"", .type = BeamType::pipe, .width = 0.508f},
        {.name = "Pipe 24\"", .type = BeamType::pipe, .width = 0.6096f},
        {.name = "Pipe 30\"", .type = BeamType::pipe, .width = 0.762f},
        {.name = "Pipe 36\"", .type = BeamType::pipe, .width = 0.9144f},
        {.name = "Pipe 42\"", .type = BeamType::pipe, .width = 1.0668f},
        {.name = "Pipe 48\"", .type = BeamType::pipe, .width = 1.2192f},
        {.name = "Custom Pipe", .type = BeamType::pipe},
        {.name = "Box Beam 3\"x3\"", .type = BeamType::box_beam, .width = 0.0762f, .height = 0.0762f},
        {.name = "Box Beam 6\"x6\"", .type = BeamType::box_beam, .width = 0.1524f, .height = 0.1524f},
        {.name = "Box Beam 12\"x12\"", .type = BeamType::box_beam, .width = 0.3048f, .height = 0.3048f},
        {.name = "Custom Box Beam", .type = BeamType::box_beam},
        {.name = "Looping Box Beam", .type = BeamType::looping_box_beam},
        {.name = "L Beam 3\"x3\"", .type = BeamType::l_beam, .width = 0.0762f, .height = 0.0762f},
        {.name = "L Beam 6\"x6\"", .type = BeamType::l_beam, .width = 0.1524f, .height = 0.1524f},
        {.name = "Custom L Beam", .type = BeamType::l_beam},
        {.name = "I/H Beam 6\"x6\"", .type = BeamType::i_beam, .width = 0.1524f, .height = 0.1524f},
        {.name = "Custom I/H Beam", .type = BeamType::i_beam},
        {.name = "C Beam 6\"x6\"", .type = BeamType::c_beam, .width = 0.1524f, .height = 0.1524f},
        {.name = "C Beam 3.5\"x10\"", .type = BeamType::c_beam, .width = 0.0889f, .height = 0.254f},
        {.name = "Custom C Beam", .type = BeamType::c_beam},
        {.name = "Wooden Chord Beam (3\"x6\")", .type = BeamType::wooden_beam, .width = 0.0635f, .height = 0.13335f},
        {.name = "Wooden Handrail Beam (2\"x6\")", .type = BeamType::wooden_beam, .width = 0.14335f, .height = 0.0381f},
        {.name = "Wooden Ledger Beam (4\"x12\")", .type = BeamType::wooden_beam, .width = 0.0889f, .height = 0.28575f},
        {.name = "Wooden Post Beam (6\"x4\")", .type = BeamType::wooden_beam, .width = 0.13335f, .height = 0.0889f},
        {.name = "Wooden Ribbon Beam (2\"x6\")", .type = BeamType::wooden_beam, .width = 0.0381f, .height = 0.13335f},
        {.name = "Custom Wooden Beam", .type = BeamType::wooden_beam},
        {.name = "Standard Wooden Catwalk", .type = BeamType::wooden_catwalk, .width = 0.7f, .height = 0.7f},
        {.name = "Custom Wooden Catwalk", .type = BeamType::wooden_catwalk},
        {.name = "Custom Steel Cable", .type = BeamType::steel_cable},
    }};

    static constexpr BeamTypeDescription NONE = {};
    static constexpr BeamTypeDescription PIPE = {.type = BeamType::pipe, .width_label = "Outer Diameter:", .snaps_to_profiles = true};
    static constexpr BeamTypeDescription LOOPING_BOX_BEAM = {.type = BeamType::looping_box_beam, .rectangular = true};
    static constexpr BeamTypeDescription L_BEAM = {
        .type = BeamType::l_beam, .width_label = "Profile Width:", .height_label = "Profile Height:", .snaps_to_profiles = true, .rectangular = true};
    static constexpr BeamTypeDescription I_BEAM = {
        .type = BeamType::i_beam, .width_label = "Profile Width:", .height_label = "Profile Height:", .snaps_to_profiles = true, .rectangular = true};
    static constexpr BeamTypeDescription BOX_BEAM = {
        .type = BeamType::box_beam, .width_label = "Profile Width:", .height_label = "Profile Height:", .snaps_to_profiles = true, .rectangular = true};
    static constexpr BeamTypeDescription WOODEN_BEAM = {
        .type = BeamType::wooden_beam, .width_label = "Profile Width:", .height_label = "Profile Height:", .snaps_to_profiles = true, .rectangular = true};
    static constexpr BeamTypeDescription WOODEN_CATWALK = {.type = BeamType::wooden_catwalk, .width_label = "Start Width:", .height_label = "End Width:", .snaps_to_profiles = true};
    static constexpr BeamTypeDescription C_BEAM = {
        .type = BeamType::c_beam, .width_label = "Profile Width:", .height_label = "Profile Height:", .snaps_to_profiles = true, .rectangular = true};
    static constexpr BeamTypeDescription STEEL_CABLE = {.type = BeamType::steel_cable, .width_label = "Outer Diameter:", .snaps_to_profiles = true};
    static constexpr BeamTypeDescriptions DESCRIPTIONS = {&NONE,     &PIPE,        &LOOPING_BOX_BEAM, &L_BEAM, &I_BEAM,
                                                          &BOX_BEAM, &WOODEN_BEAM, &WOODEN_CATWALK,   &C_BEAM, &STEEL_CABLE};
    auto const& profiles = PROFILES;
    ProfileSearch search{.type = type};
    auto two_dimensions = false;
    auto snaps = false;
    auto const* description = type > BeamType::steel_cable ? nullptr : DESCRIPTIONS[static_cast<std::size_t>(type)];
    if (description != nullptr && description->height_label != nullptr) {
        two_dimensions = true;
        snaps = description->snaps_to_profiles;
        auto const has_width = description->width_label != nullptr;
        for (std::size_t index = 0; index < profiles.size(); ++index) {
            auto const& profile = profiles[index];
            if (!search.matches(profile)) {
                continue;
            }
            auto const width_distance = has_width ? std::fabs(width - profile.width) : 0.0f;
            search.consider(index, width_distance + std::fabs(height - profile.height));
            if (snaps) {
                search.remember_custom(index);
            }
        }
    } else if (description != nullptr && description->width_label != nullptr) {
        snaps = description->snaps_to_profiles;
        for (std::size_t index = 0; index < profiles.size(); ++index) {
            auto const& profile = profiles[index];
            if (!search.matches(profile)) {
                continue;
            }
            search.consider(index, std::fabs(width - profile.width));
            if (snaps) {
                search.remember_custom(index);
            }
        }
    } else {
        snaps = description != nullptr && description->snaps_to_profiles;
        for (std::size_t index = 0; index < profiles.size(); ++index) {
            if (!search.matches(profiles[index])) {
                continue;
            }
            search.consider_first(index);
            if (snaps) {
                search.remember_custom(index);
            }
        }
    }
    if (search.best_index == -1) {
        return -1;
    }
    if (!snaps) {
        *size = {.x = width, .y = height};
        return search.best_index;
    }
    if (search.best_index == search.custom_index || keeps_size) {
        *size = {.x = width, .y = height};
        return search.custom_index;
    }
    auto const& profile = profiles[static_cast<std::size_t>(search.best_index)];
    auto const tolerance = 0.01f;
    auto const width_threshold = (width < profile.width ? width : profile.width) * tolerance;
    if (search.best_distance > width_threshold) {
        *size = {.x = width, .y = height};
        return search.custom_index;
    }
    if (two_dimensions) {
        auto const height_threshold = tolerance * (height < profile.height ? height : profile.height);
        if (search.best_distance > height_threshold) {
            *size = {.x = width, .y = height};
            return search.custom_index;
        }
    }
    *size = {.x = profile.width, .y = profile.height};
    return search.best_index;
}
}
