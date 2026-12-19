#include "engine/entity_parameters.hpp"

#include "engine/bounding_volume.hpp"
#include "engine/engine.hpp"
#include "engine/game_object.hpp"
#include "engine/obb_intersection_object.hpp"
#include "engine/program_environment.hpp"
#include "engine/vector.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t SMALL_PARAMETER_COUNT_LIMIT = 5;
constexpr std::size_t SMALL_ENTITY_PARAMETERS_LIMIT = 6;
constexpr std::size_t SMALL_ENTITY_PARAMETERS_LIST = 0;
constexpr std::size_t LARGE_ENTITY_PARAMETERS_LIST = 1;

using EntityParametersFreeList = std::vector<std::unique_ptr<EntityParameters>>;

IntrusivePointer<EntityParameters> reuse_entity_parameters(EntityParametersFreeList& list, EntityParametersFreeList::reverse_iterator found,
                                                           std::uint32_t count) {
    auto parameters = IntrusivePointer<EntityParameters>::retained(found->release());
    list.erase(std::next(found).base());
    parameters->requested_count = static_cast<std::uint16_t>(count);
    return parameters;
}

IntrusivePointer<EntityParameters> take_large_entity_parameters(std::uint32_t count) {
    auto& list = entity_parameters_free_lists()[LARGE_ENTITY_PARAMETERS_LIST];
    auto found = std::find_if(list.rbegin(), list.rend(), [count](auto const& parameters) { return parameters->values.size() == count; });
    if (found == list.rend()) {
        found = std::find_if(list.rbegin(), list.rend(), [count](auto const& parameters) { return parameters->values.size() > count; });
    }
    if (found == list.rend()) {
        return IntrusivePointer<EntityParameters>(new EntityParameters(static_cast<std::uint16_t>(count), true));
    }
    return reuse_entity_parameters(list, found, count);
}
}

EntityParameters::EntityParameters(std::uint16_t count, bool from_pool) : values(count), requested_count(count), pooled(from_pool) {
}

void EntityParameters::release() {
    release_reference();
}

bool EntityParameters::release_reference() {
    if (std::atomic_ref{reference_count}.fetch_sub(1, std::memory_order_acq_rel) != 1) {
        return false;
    }
    if (!pooled) {
        delete this;
        return true;
    }
    auto const list = values.size() < SMALL_ENTITY_PARAMETERS_LIMIT ? SMALL_ENTITY_PARAMETERS_LIST : LARGE_ENTITY_PARAMETERS_LIST;
    entity_parameters_free_lists()[list].emplace_back(this);
    return true;
}

void EntityParameters::add_item_references(std::int32_t count) {
    std::atomic_ref{reference_count}.fetch_add(count, std::memory_order_relaxed);
}

bool EntityParameters::queued() {
    return std::atomic_ref{reference_count}.load(std::memory_order_acquire) > 1;
}

std::array<EntityParametersFreeList, 2>& entity_parameters_free_lists() {
    static std::array<EntityParametersFreeList, 2> free_lists;
    return free_lists;
}

IntrusivePointer<EntityParameters> take_entity_parameters(std::uint32_t count) {
    if (count > SMALL_PARAMETER_COUNT_LIMIT) {
        return take_large_entity_parameters(count);
    }
    auto& list = entity_parameters_free_lists()[SMALL_ENTITY_PARAMETERS_LIST];
    if (list.empty()) {
        IntrusivePointer<EntityParameters> parameters(new EntityParameters(SMALL_PARAMETER_COUNT_LIMIT, true));
        parameters->requested_count = static_cast<std::uint16_t>(count);
        return parameters;
    }
    return reuse_entity_parameters(list, list.rbegin(), count);
}

void EntityParameters::resize_shader_parameter_block(IntrusivePointer<EntityParameters>& block, std::uint32_t count) {
    auto const requested = static_cast<std::uint16_t>(count);
    if (!block) {
        block = IntrusivePointer<EntityParameters>(new EntityParameters(requested, false));
    } else if (block->values.size() < count) {
        IntrusivePointer<EntityParameters> grown(new EntityParameters(requested, false));
        std::ranges::copy(block->values, grown->values.begin());
        block = std::move(grown);
    }
    block->requested_count = requested;
}

namespace {
constexpr std::uint32_t BONE_ROW_COUNT = 3;
}

Matrix4x4<float> EntityParameters::skin_matrix(Vector4<float> const& weights) const {
    Vector4<float> row_a;
    Vector4<float> row_b;
    Vector4<float> row_c;
    for (auto const weight : {weights.x, weights.y, weights.z, weights.w}) {
        if (weight == 0.0f) {
            continue;
        }
        auto const index = static_cast<std::int32_t>(weight);
        if (index < 0) {
            continue;
        }
        if (static_cast<std::uint32_t>(index) + BONE_ROW_COUNT > requested_count) {
            continue;
        }
        auto const fraction = weight - static_cast<float>(index);
        auto const scale = fraction + fraction;
        auto const* const rows = values.data() + static_cast<std::uint32_t>(index);
        auto const term_a = rows[0] * scale;
        row_a = row_a + term_a;
        auto const term_b = rows[1] * scale;
        row_b = row_b + term_b;
        auto const term_c = rows[2] * scale;
        row_c = row_c + term_c;
    }
    return {{{
        {.x = row_a.x, .y = row_b.x, .z = row_c.x, .w = 0},
        {.x = row_a.y, .y = row_b.y, .z = row_c.y, .w = 0},
        {.x = row_a.z, .y = row_b.z, .z = row_c.z, .w = 0},
        {.x = row_a.w, .y = row_b.w, .z = row_c.w, .w = 1},
    }}};
}
}
