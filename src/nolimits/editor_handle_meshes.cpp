#include "nolimits/editor_handle_meshes.hpp"

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/scene_model.hpp"
#include "nolimits/edit_object_level_of_detail_mesh.hpp"
#include "nolimits/editor_palette.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/material_cache.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr std::uint32_t BALL_LEVEL_COUNT = 3;
constexpr std::uint8_t BALL_MATERIAL_INDEX = 0xc;
constexpr std::array<float, 3> BALL_DISTANCES = {10.0f, 30.0f, 200.0f};

struct SingleLevelShape {
    char const* model_path;
    float distance;
    char const* material_name;
    std::uint8_t material_index;
};

struct MaterialBinding {
    std::string name;
    engine::IntrusivePointer<engine::Material> material;

    MaterialBinding() = default;
    MaterialBinding(MaterialBinding&&) noexcept = default;
    MaterialBinding& operator=(MaterialBinding&&) noexcept = default;

    MaterialBinding(MaterialBinding const& other) : name(other.name), material(engine::IntrusivePointer<engine::Material>::retained(other.material.get())) {}
};

constexpr SingleLevelShape DISC_SHAPE = {.model_path = "base:data/objects/disc.lwo", .distance = 900.0f, .material_name = "mat", .material_index = 0xc};
constexpr SingleLevelShape DISC_HEX_SHAPE = {.model_path = "base:data/objects/disc_hex.lwo", .distance = 400.0f, .material_name = "mat", .material_index = 0xc};
constexpr SingleLevelShape DIAMOND_SHAPE = {.model_path = "base:data/objects/diamond.lwo", .distance = 400.0f, .material_name = "diamond", .material_index = 0xc};
constexpr SingleLevelShape BARREL_SHAPE = {.model_path = "base:data/objects/barrel_L.lwo", .distance = 400.0f, .material_name = "mat", .material_index = 0xc};
constexpr SingleLevelShape PLUG_SHAPE = {.model_path = "base:data/objects/plug.lwo", .distance = 400.0f, .material_name = "plug", .material_index = 0xc};
constexpr SingleLevelShape SOCKET_SHAPE = {.model_path = "base:data/objects/socket.lwo", .distance = 400.0f, .material_name = "socket", .material_index = 0xc};
constexpr SingleLevelShape CONE_SHAPE = {.model_path = "base:data/objects/cone.lwo", .distance = 400.0f, .material_name = "cone", .material_index = 0xc};
constexpr SingleLevelShape ARROW_SHAPE = {.model_path = "base:data/objects/arrow.lwo", .distance = 400.0f, .material_name = "arrow", .material_index = 0xc};
constexpr SingleLevelShape SEPARATOR_DISC_SHAPE = {.model_path = "base:data/objects/separator_disc.lwo", .distance = 400.0f, .material_name = "disc", .material_index = 0xc};
constexpr SingleLevelShape SEPARATOR_DISC_SMALL_SHAPE = {.model_path = "base:data/objects/separator_disc_small.lwo", .distance = 400.0f, .material_name = "disc", .material_index = 0xc};
constexpr SingleLevelShape FOOTER_SHAPE = {.model_path = "base:data/objects/footer.lwo", .distance = 400.0f, .material_name = "footer", .material_index = 0xd};
constexpr SingleLevelShape FOOTER_WOOD_ROUND_SHAPE = {.model_path = "base:data/objects/footer_wood_round.lwo", .distance = 400.0f, .material_name = "footer", .material_index = 0xd};

EditObjectLevelOfDetailMesh* mesh_in_slot(std::uint32_t slot_index) {
    return static_cast<EditObjectLevelOfDetailMesh*>(editor_handle_mesh_slots[slot_index].get());
}

}

EditObjectLevelOfDetailMesh* load_editor_handle_mesh(engine::JobState* job, std::uint32_t slot_index, std::int32_t level_count,
                                                     char const* const* model_paths, float const* distances, std::uint32_t forced_level,
                                                     std::uint32_t color, char const* material_name, std::uint8_t material_index) {
    if (auto* const cached = mesh_in_slot(slot_index); cached != nullptr) {
        return cached;
    }
    std::vector<MaterialBinding> bindings;
    MaterialBinding binding;
    binding.name.assign(material_name);
    {
        auto material = colored_material(job, material_index, color);
        binding.material = engine::IntrusivePointer<engine::Material>::retained(material.get());
        material.reset();
    }
    bindings.push_back(binding);
    if (auto* const cached = mesh_in_slot(slot_index); cached != nullptr) {
        return cached;
    }
    engine::SceneLoadOptions options;
    engine::FilePath file;
    engine::FilePath directory;
    auto* const created = new EditObjectLevelOfDetailMesh;
    editor_handle_mesh_slots[slot_index].reset(created);
    for (std::int32_t level = 0; level < level_count; ++level) {
        {
            engine::FilePath path(model_paths[level]);
            file.assign_moved(path);
        }
        directory.assign(file);
        directory.reduce_to_directory();
        auto scene = engine::load_scene_model(*job, file, directory, &options);
        if (scene.get() == nullptr) {
            continue;
        }
        auto* const model = scene.get();
        if (!model->has_meshes()) {
            continue;
        }
        for (auto const& entry : bindings) {
            auto found = scene->find_scene_material(entry.name.c_str());
            if (found.get() != nullptr) {
                model->replace_material(static_cast<engine::RefObject*>(found.get()), static_cast<engine::RefObject*>(entry.material.get()), false);
            }
        }
        model->merge_meshes();
        auto const mesh = model->mesh_reference(0);
        auto* const standard = mesh->as_standard_mesh();
        if (standard != nullptr) {
            mesh_in_slot(slot_index)->add_level(static_cast<std::uint32_t>(level), distances[level], standard, static_cast<std::uint32_t>(level) == forced_level);
        }
    }
    return mesh_in_slot(slot_index);
}

namespace {

EditObjectLevelOfDetailMesh* ball_mesh(engine::JobState* job, std::uint32_t slot_index, std::uint32_t color) {
    if (auto* const cached = mesh_in_slot(slot_index); cached != nullptr) {
        return cached;
    }
    static constexpr std::array<char const*, 3> model_paths = {"base:data/objects/ball_tess3.lwo", "base:data/objects/ball_tess2.lwo", "base:data/objects/ball_tess1.lwo"};
    return load_editor_handle_mesh(job, slot_index, BALL_LEVEL_COUNT, model_paths.data(), BALL_DISTANCES.data(), 1, color, "ball",
                                   BALL_MATERIAL_INDEX);
}

EditObjectLevelOfDetailMesh* single_level_mesh(engine::JobState* job, std::uint32_t slot_index, std::uint32_t color, SingleLevelShape const& shape) {
    char const* model_path = shape.model_path;
    float distance = shape.distance;
    return load_editor_handle_mesh(job, slot_index, 1, &model_path, &distance, 0, color, shape.material_name, shape.material_index);
}

}

EditObjectLevelOfDetailMesh* editor_ball_mesh_white(engine::JobState* job) {
    return ball_mesh(job, 0x0, 0xffffffff);
}

EditObjectLevelOfDetailMesh* editor_ball_mesh_red(engine::JobState* job) {
    return ball_mesh(job, 0x7, 0xff0000ff);
}

EditObjectLevelOfDetailMesh* editor_ball_mesh_dark_red(engine::JobState* job) {
    return ball_mesh(job, 0x6, 0xff000080);
}

EditObjectLevelOfDetailMesh* editor_ball_mesh_blue(engine::JobState* job) {
    return ball_mesh(job, 0x2, 0xffff0000);
}

EditObjectLevelOfDetailMesh* editor_ball_mesh_dark_blue(engine::JobState* job) {
    return ball_mesh(job, 0x5, 0xff800000);
}

EditObjectLevelOfDetailMesh* editor_ball_mesh_light_blue(engine::JobState* job) {
    return ball_mesh(job, 0x3, 0xffff6060);
}

EditObjectLevelOfDetailMesh* editor_ball_mesh_pale_blue(engine::JobState* job) {
    return ball_mesh(job, 0x4, 0xffff8080);
}

EditObjectLevelOfDetailMesh* editor_ball_mesh_magenta(engine::JobState* job) {
    return ball_mesh(job, 0x8, 0xffff00ff);
}

EditObjectLevelOfDetailMesh* editor_ball_mesh_purple(engine::JobState* job) {
    return ball_mesh(job, 0x9, 0xff800080);
}

EditObjectLevelOfDetailMesh* editor_ball_mesh_brown(engine::JobState* job) {
    return ball_mesh(job, 0xa, 0xff004080);
}

EditObjectLevelOfDetailMesh* editor_ball_mesh_ochre(engine::JobState* job) {
    return ball_mesh(job, 0xb, 0xff0080c0);
}

EditObjectLevelOfDetailMesh* editor_disc_mesh_green(engine::JobState* job) {
    return single_level_mesh(job, 0x10, 0xff00aa00, DISC_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_disc_mesh_lime(engine::JobState* job) {
    return single_level_mesh(job, 0x11, 0xff00ff00, DISC_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_disc_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0xf, 0xffffffff, DISC_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_disc_mesh_magenta(engine::JobState* job) {
    return single_level_mesh(job, 0x12, 0xffff00ff, DISC_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_disc_mesh_purple(engine::JobState* job) {
    return single_level_mesh(job, 0x13, 0xff800080, DISC_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_disc_hex_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0x14, 0xffffffff, DISC_HEX_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_disc_hex_mesh_silver(engine::JobState* job) {
    return single_level_mesh(job, 0x15, 0xffc0c0c0, DISC_HEX_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_disc_hex_mesh_gray(engine::JobState* job) {
    return single_level_mesh(job, 0x16, 0xff808080, DISC_HEX_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_diamond_mesh_orange(engine::JobState* job) {
    return single_level_mesh(job, 0x1d, 0xff0080ff, DIAMOND_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_diamond_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0x1c, 0xffffffff, DIAMOND_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_diamond_mesh_amber(engine::JobState* job) {
    return single_level_mesh(job, 0x1e, 0xff00c0ff, DIAMOND_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_diamond_mesh_red(engine::JobState* job) {
    return single_level_mesh(job, 0x1f, 0xff0000ff, DIAMOND_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_diamond_mesh_dark_red(engine::JobState* job) {
    return single_level_mesh(job, 0x20, 0xff000080, DIAMOND_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_diamond_mesh_brown(engine::JobState* job) {
    return single_level_mesh(job, 0x21, 0xff004080, DIAMOND_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_diamond_mesh_ochre(engine::JobState* job) {
    return single_level_mesh(job, 0x22, 0xff0080c0, DIAMOND_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_barrel_mesh_orange(engine::JobState* job) {
    return single_level_mesh(job, 0x19, 0xff0080ff, BARREL_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_barrel_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0x1b, 0xffffffff, BARREL_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_barrel_mesh_amber(engine::JobState* job) {
    return single_level_mesh(job, 0x1a, 0xff00c0ff, BARREL_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_plug_mesh_blue(engine::JobState* job) {
    return single_level_mesh(job, 0x23, 0xffff0000, PLUG_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_plug_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0x24, 0xffffffff, PLUG_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_plug_mesh_pale_blue(engine::JobState* job) {
    return single_level_mesh(job, 0x25, 0xffff8080, PLUG_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_socket_mesh_blue(engine::JobState* job) {
    return single_level_mesh(job, 0x26, 0xffff0000, SOCKET_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_socket_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0x27, 0xffffffff, SOCKET_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_socket_mesh_pale_blue(engine::JobState* job) {
    return single_level_mesh(job, 0x28, 0xffff8080, SOCKET_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_cone_mesh_green(engine::JobState* job) {
    return single_level_mesh(job, 0xd, 0xff00aa00, CONE_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_cone_mesh_lime(engine::JobState* job) {
    return single_level_mesh(job, 0xe, 0xff00ff00, CONE_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_cone_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0xc, 0xffffffff, CONE_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_arrow_mesh_green(engine::JobState* job) {
    return single_level_mesh(job, 0x17, 0xff00aa00, ARROW_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_arrow_mesh_lime(engine::JobState* job) {
    return single_level_mesh(job, 0x18, 0xff00ff00, ARROW_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_separator_disc_mesh_teal(engine::JobState* job) {
    return single_level_mesh(job, 0x29, 0xff808000, SEPARATOR_DISC_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_separator_disc_mesh_light_cyan(engine::JobState* job) {
    return single_level_mesh(job, 0x2a, 0xffffff40, SEPARATOR_DISC_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_separator_disc_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0x2b, 0xffffffff, SEPARATOR_DISC_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_separator_disc_small_mesh_turquoise(engine::JobState* job) {
    return single_level_mesh(job, 0x2c, 0xffdede00, SEPARATOR_DISC_SMALL_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_separator_disc_small_mesh_light_cyan(engine::JobState* job) {
    return single_level_mesh(job, 0x2d, 0xffffff40, SEPARATOR_DISC_SMALL_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_separator_disc_small_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0x2e, 0xffffffff, SEPARATOR_DISC_SMALL_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_footer_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0x31, 0xffffffff, FOOTER_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_footer_mesh_silver(engine::JobState* job) {
    return single_level_mesh(job, 0x30, 0xffc0c0c0, FOOTER_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_footer_mesh_gray(engine::JobState* job) {
    return single_level_mesh(job, 0x2f, 0xff808080, FOOTER_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_footer_wood_round_mesh_white(engine::JobState* job) {
    return single_level_mesh(job, 0x34, 0xffffffff, FOOTER_WOOD_ROUND_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_footer_wood_round_mesh_silver(engine::JobState* job) {
    return single_level_mesh(job, 0x33, 0xffc0c0c0, FOOTER_WOOD_ROUND_SHAPE);
}

EditObjectLevelOfDetailMesh* editor_footer_wood_round_mesh_gray(engine::JobState* job) {
    return single_level_mesh(job, 0x32, 0xff808080, FOOTER_WOOD_ROUND_SHAPE);
}

}
