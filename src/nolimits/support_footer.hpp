#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/wear_type.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct Entity;
struct GameObject;
struct JobState;
struct RefObject;
}

namespace nolimits {
struct CoasterStyleSettings;
struct GameObjectRegistrationTarget;
struct CoasterIntern;
struct PathTable;
struct Support;
struct SupportBeam;
struct SupportNodeMainBeam;

enum class FooterType {
    steel_box = 0,
    steel_round = 1,
    wood_square = 2,
    wood_round = 3,
};

enum class FooterConnectionStyle {
    simple = 0,
    extended_a = 1,
    extended_b = 2,
};

struct SupportFooterColor {
    std::int32_t color = 0;
    WearType wear_type = WearType::middle;
    bool tinted = false;

    engine::IntrusivePointer<engine::RefObject> spine_material(PathTable* table, engine::JobState* job_state, std::int32_t cap_mode) const;
};

void apply_support_tint(engine::GameObject* object);

engine::IntrusivePointer<engine::Entity> create_support_footer_entity(engine::JobState* job_state, GameObjectRegistrationTarget* target, PathTable* table,
                                                              engine::Vector3<float> const* position, SupportFooterColor const* color,
                                                              SupportNodeMainBeam const* beam, FooterType type, FooterConnectionStyle connection_style,
                                                              float rotation, float ground_height, float value, std::uint32_t const* size_flag);

}
