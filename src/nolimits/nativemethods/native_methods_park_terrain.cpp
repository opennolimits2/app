#include "nolimits/nativemethods/native_methods.hpp"

#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_edit_record.hpp"
#include "nolimits/terrain_vertex.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {
using engine::nlvm::NativeContext;

}

void park_get_terrain_vertex_dim_x(VMState* state) {
    state->native_discard_reference();
    auto const* const terrain = Editor::current_terrain();
    state->native_push_int(terrain != nullptr ? terrain->vertex_count_x : 0);
}

void park_get_terrain_vertex_dim_y(VMState* state) {
    state->native_discard_reference();
    auto const* const terrain = Editor::current_terrain();
    state->native_push_int(terrain != nullptr ? terrain->vertex_count_z : 0);
}

void park_get_terrain_height_at_vertex(VMState* state) {
    auto const z = state->native_pop_int();
    auto const x = state->native_pop_int();
    state->native_discard_reference();
    auto const* const editor = editor_instance.get();
    float height = 0.0f;
    if (editor != nullptr && editor->park != nullptr) {
        auto const* const terrain = editor->park->terrain.get();
        if (terrain == nullptr || x < 0 || x >= terrain->vertex_count_x || z < 0 || z >= terrain->vertex_count_z) {
            NativeContext const context{.state = state};
            throw_native_error(&context, engine::nlvm::index_out_of_bounds_exception_name());
        }
        height = terrain_height_from_stored(terrain->vertices[terrain->vertex_count_z * x + z].height);
    }
    state->native_push_float(height);
}

void park_get_terrain_heights_at_vertices(VMState* state) {
    auto const heights = state->native_pop_reference();
    auto const destination_z = state->native_pop_int();
    auto const destination_x = state->native_pop_int();
    auto const count_z = state->native_pop_int();
    auto const count_x = state->native_pop_int();
    auto const first_z = state->native_pop_int();
    auto first_x = state->native_pop_int();
    state->native_discard_reference();
    auto const* const editor = editor_instance.get();
    if (editor == nullptr || editor->park == nullptr) {
        return;
    }
    auto const heights_lock = state->native_lock_object(heights);
    SimulationLock const lock;
    auto const* const terrain = editor->park->terrain.get();
    auto const terrain_count_x = terrain != nullptr ? terrain->vertex_count_x : 0;
    auto const terrain_count_z = terrain != nullptr ? terrain->vertex_count_z : 0;
    if (first_x < 0 || first_z < 0 || (count_x | count_z) < 0 || destination_x < 0 || destination_z < 0 || first_x + count_x > terrain_count_x ||
        first_z + count_z > terrain_count_z) {
        NativeContext const context{.state = state};
        throw_native_error(&context, "ArrayIndexOutOfBoundsException");
    }
    if (terrain == nullptr || count_z == 0 || count_x < 1) {
        return;
    }
    if (count_z <= 0) {
        auto row_index = destination_x;
        for (auto remaining = count_x; remaining != 0; --remaining) {
            auto const row = state->native_get_checked_reference_in_array(&heights_lock, row_index);
            auto const row_lock = state->native_lock_object(row);
            ++row_index;
        }
        return;
    }
    for (std::int32_t row_offset = 0; row_offset != count_x; ++row_offset) {
        auto const row = state->native_get_checked_reference_in_array(&heights_lock, row_offset + destination_x);
        auto const row_lock = state->native_lock_object(row);
        auto vertex_z = static_cast<std::int64_t>(first_z);
        auto destination_index = destination_z;
        for (auto remaining = count_z; remaining != 0; --remaining) {
            auto const index = static_cast<std::int64_t>(first_x) * static_cast<std::int64_t>(terrain->vertex_count_z) + vertex_z;
            auto const height = terrain_height_from_stored(terrain->vertices[index].height);
            state->native_set_checked_float_in_array(&row_lock, destination_index, height);
            ++destination_index;
            ++vertex_z;
        }
        ++first_x;
    }
}

void park_set_terrain_height_at_vertex(VMState* state) {
    auto const height = state->native_pop_float();
    auto const z = state->native_pop_int();
    auto const x = state->native_pop_int();
    state->native_discard_reference();
    SimulationLock const lock;
    auto* const editor = editor_instance.get();
    if (editor == nullptr || editor->park == nullptr) {
        return;
    }
    auto* const park = editor->park.get();
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr || x < 0 || x >= terrain->vertex_count_x || z < 0 || z >= terrain->vertex_count_z) {
        NativeContext const context{.state = state};
        throw_native_error(&context, engine::nlvm::index_out_of_bounds_exception_name());
    }
    if (height == terrain_height_from_stored(terrain->vertices[terrain->vertex_count_z * x + z].height)) {
        return;
    }
    terrain->begin_modification(0, nullptr, true);
    terrain->set_vertex_height(nullptr, height, x, z, false);
    auto const changed_region = terrain->dirty_rect;
    terrain->finish_modification(nullptr, true);
    editor->clear_commands();
    park->add_changed_terrain_rect(&changed_region);
    park->update_changes(nullptr);
}

void park_set_terrain_heights_at_vertices(VMState* state) {
    auto const first_z = state->native_pop_int();
    auto const first_x = state->native_pop_int();
    auto const count_z = state->native_pop_int();
    auto const count_x = state->native_pop_int();
    auto const source_z = state->native_pop_int();
    auto const source_x = state->native_pop_int();
    auto const heights = state->native_pop_reference();
    state->native_discard_reference();
    SimulationLock const lock;
    auto* const editor = editor_instance.get();
    if (editor == nullptr || editor->park == nullptr) {
        return;
    }
    auto* const park = editor->park.get();
    auto* const terrain = park->terrain.get();
    auto const terrain_count_x = terrain != nullptr ? terrain->vertex_count_x : 0;
    auto const terrain_count_z = terrain != nullptr ? terrain->vertex_count_z : 0;
    auto const heights_lock = state->native_lock_object(heights);
    if (source_x < 0 || source_z < 0 || (count_x | count_z) < 0 || first_x < 0 || first_z < 0 || count_x + first_x > terrain_count_x ||
        count_z + first_z > terrain_count_z) {
        NativeContext const context{.state = state};
        throw_native_error(&context, "ArrayIndexOutOfBoundsException");
    }
    if (terrain == nullptr || count_z == 0) {
        return;
    }
    terrain->begin_modification(0, nullptr, true);
    if (count_x >= 1) {
        if (count_z <= 0) {
            auto row_index = source_x;
            for (auto remaining = count_x; remaining != 0; --remaining, ++row_index) {
                auto const row = state->native_get_checked_reference_in_array(&heights_lock, row_index);
                auto const row_lock = state->native_lock_object(row);
            }
        } else {
            for (std::int32_t row_offset = 0; row_offset != count_x; ++row_offset) {
                auto const row = state->native_get_checked_reference_in_array(&heights_lock, row_offset + source_x);
                auto const row_lock = state->native_lock_object(row);
                auto source_index = source_z;
                auto vertex_z = first_z;
                for (auto remaining = count_z; remaining != 0; --remaining, ++source_index, ++vertex_z) {
                    auto const height = state->native_get_checked_float_in_array(&row_lock, source_index);
                    terrain->set_vertex_height(nullptr, height, row_offset + first_x, vertex_z, false);
                }
            }
        }
    }
    auto const changed_region = terrain->dirty_rect;
    terrain->finish_modification(nullptr, true);
    editor->clear_commands();
    park->add_changed_terrain_rect(&changed_region);
    park->update_changes(nullptr);
}
}
