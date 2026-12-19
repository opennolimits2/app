
#include "nolimits/tree_tool.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/directory_creation.hpp"
#include "engine/file_find.hpp"
#include "engine/system.hpp"
#include "engine/xml.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/csv_helper.hpp"
#include "engine/dbo_conversion.hpp"
#include "engine/engine.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/gltf_export.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/lightwave/lightwave_export.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/loader.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/model_loader.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/shader_program.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "nolimits/creation_mesh_template.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_clip.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"
#include "nolimits/tree_it_lod.hpp"
#include "nolimits/tree_it_mesh_slots.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr auto LEAF_QUESTION_BUTTONS = engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon | engine::gui::MessageDialogFlag::second_default;
constexpr std::uint32_t alpha_tested_flags = 0x81;
constexpr std::uint32_t cull_info_flag = 0x1;
constexpr std::uint32_t double_sided_flag = 0x80;
constexpr std::uint32_t PALETTE_SET_COUNT = 8;

constexpr std::array<std::uint32_t, 9> DEFAULT_PALETTE = {0xff69a7e2, 0xff4e9ad3, 0xff877dc8, 0xff5ea2bd, 0xff62a4a1,
                                                          0xff6379be, 0xffabbfe6, 0xff7aafc6, 0xff606fbf};
constexpr std::array<std::uint32_t, 9> AUTUMN_TWO_PALETTE = {0xff5f9de2, 0xff4490d3, 0xff7d73c8, 0xff5498bd, 0xff589aa1,
                                                             0xff596fbe, 0xffa1b5e6, 0xff70a5c6, 0xff5665bf};
constexpr std::array<std::uint32_t, 9> AUTUMN_THREE_PALETTE = {0xff5593e2, 0xff3a86d3, 0xff7369c8, 0xff4a8ebd, 0xff4e90a1,
                                                               0xff4f65be, 0xff97abe6, 0xff669bc6, 0xff4c5bbf};
constexpr std::array<std::uint32_t, 3> DARKER_ONE_PALETTE = {0xff736e73, 0xff716b71, 0xff6f686f};
constexpr std::array<std::uint32_t, 3> DARKER_TWO_PALETTE = {0xff696469, 0xff676167, 0xff655e65};
constexpr std::array<std::uint32_t, 3> DARKER_THREE_PALETTE = {0xff5f5a5f, 0xff5d575d, 0xff5b545b};
constexpr std::array<std::uint32_t, 4> DESATURATION_ONE_PALETTE = {0xff7d697d, 0xff7d6e7d, 0xff7d737d, 0xff7d787d};
constexpr std::array<std::uint32_t, 4> DESATURATION_TWO_PALETTE = {0xff786478, 0xff786978, 0xff786e78, 0xff787378};
constexpr std::array<std::uint32_t, 4> DESATURATION_THREE_PALETTE = {0xff735f73, 0xff736473, 0xff736973, 0xff736e73};
constexpr std::array<std::int32_t, PALETTE_SET_COUNT> PALETTE_COLOR_COUNTS = {8, 8, 2, 2, 2, 3, 3, 3};
constexpr std::array<std::uint32_t const*, PALETTE_SET_COUNT> PALETTES = {
    AUTUMN_TWO_PALETTE.data(),   AUTUMN_THREE_PALETTE.data(),      DARKER_ONE_PALETTE.data(),       DARKER_TWO_PALETTE.data(),
    DARKER_THREE_PALETTE.data(), DESATURATION_ONE_PALETTE.data(), DESATURATION_TWO_PALETTE.data(), DESATURATION_THREE_PALETTE.data(),
};

void add_unique(std::vector<std::int32_t>& values, std::int32_t value) {
    if (std::find(values.begin(), values.end(), value) == values.end()) {
        values.push_back(value);
    }
}

std::vector<std::int32_t> material_vertices(engine::StandardMesh* mesh, std::int32_t entry_total, engine::RefObject* material) {
    std::vector<std::int32_t> vertices;
    for (std::int32_t entry_index = 0; entry_index != entry_total; ++entry_index) {
        auto* const entry = mesh->node_container()->face(entry_index);
        if (entry->material.get() != material) {
            continue;
        }
        add_unique(vertices, entry->vertices[0]);
        add_unique(vertices, entry->vertices[1]);
        add_unique(vertices, entry->vertices[2]);
    }
    return vertices;
}

}

bool TreeTool::material_is_used(engine::Model* model, engine::RefObject* material) {
    auto const mesh_total = static_cast<std::int32_t>(model->mesh_count());
    for (std::int32_t mesh_index = 0; mesh_index < mesh_total; ++mesh_index) {
        auto* const mesh = model->mesh_at(mesh_index)->as_standard_mesh();
        if (mesh == nullptr) {
            continue;
        }
        auto const entry_total = mesh->node_container()->face_count();
        if (entry_total < 1) {
            continue;
        }
        for (std::int32_t entry_index = 0; entry_index != entry_total; ++entry_index) {
            if (mesh->node_container()->face(entry_index)->material.get() == material) {
                return true;
            }
        }
    }
    return false;
}

TreeTool::MaterialTriangles TreeTool::collect_material_triangles(engine::StandardMesh* mesh, engine::RefObject* material,
                                                                                 std::int32_t entry_total) {
    MaterialTriangles collected;
    for (std::int32_t entry_index = 0; entry_index != entry_total; ++entry_index) {
        auto* const entry = mesh->node_container()->face(entry_index);
        if (entry->material.get() != material) {
            continue;
        }
        collected.triangles.push_back(entry_index);
        add_unique(collected.vertices, entry->vertices[0]);
        add_unique(collected.vertices, entry->vertices[1]);
        add_unique(collected.vertices, entry->vertices[2]);
    }
    return collected;
}

bool TreeTool::contains_name(std::vector<std::string> const& names, std::string const& name) {
    for (auto const& candidate : names) {
        if (candidate == name) {
            return true;
        }
    }
    return false;
}

void TreeTool::report_message(char const* text) {
    auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::error_icon;
    engine::gui::MessageDialog::show_modal(title.c_str(), text, &buttons);
}

TreeTool::TreeTool(std::string const& title_text) : title(title_text) {
}

bool TreeTool::tree_it_paths_differ(engine::FilePath const& first, engine::FilePath const& second) {
    if (first.text.size() != second.text.size()) {
        return true;
    }
    if (first.text.empty()) {
        return false;
    }
    return !std::equal(first.text.begin(), first.text.end(), second.text.begin());
}

std::int32_t TreeTool::validate_lods() {
    auto const& lod_paths = settings.lod_paths;
    engine::FilePath directory(lod_paths[0]);
    directory.reduce_to_directory();
    if (lod_paths[1].text.empty()) {
        return 1;
    }
    engine::FilePath other;
    if (lod_paths[1].text.empty() || !engine::File::path_exists(lod_paths[1]) || engine::File::path_is_directory(lod_paths[1])) {
        report_message("LOD 1 not existing.");
        return 0;
    }
    other = lod_paths[1];
    other.reduce_to_directory();
    if (tree_it_paths_differ(other, directory)) {
        report_message("LOD 1 must be in the same folder as LOD 0.");
        return 0;
    }
    if (lod_paths[2].text.empty()) {
        return 2;
    }
    if (!engine::File::path_exists(lod_paths[2]) || engine::File::path_is_directory(lod_paths[2])) {
        report_message("LOD 2 not existing.");
        return 0;
    }
    other = lod_paths[2];
    other.reduce_to_directory();
    if (tree_it_paths_differ(other, directory)) {
        report_message("LOD 2 must be in the same folder as LOD 0.");
        return 0;
    }
    return 3;
}

std::string TreeTool::make_sprite_material_name(TreeItLod* lods, std::int32_t count) {
    std::string name("spritemat");
    if (!(settings.generate_sprite && count >= 1)) {
        return name;
    }
    std::int32_t previous = 0;
    for (;;) {
        auto const started_with = previous;
        auto restarted = false;
        for (std::int32_t index = 0; index != count; ++index) {
            if (lods[index].model == nullptr) {
                continue;
            }
            auto existing = lods[index].model->find_scene_material(name.c_str());
            if (existing.get() == nullptr) {
                continue;
            }
            existing.reset();
            previous = 1;
            name.push_back('0');
            restarted = true;
            break;
        }
        if (restarted) {
            continue;
        }
        previous = 1;
        if ((started_with & 1) == 0) {
            return name;
        }
    }
}

bool TreeTool::classify_materials(TreeItLod* lod) {
    std::vector<std::string> plant_names;
    plant_names.emplace_back("bark01");
    plant_names.emplace_back("bark02");
    plant_names.emplace_back("bark03");
    plant_names.emplace_back("bark04");
    plant_names.emplace_back("bark05");
    plant_names.emplace_back("bark06");
    plant_names.emplace_back("bark07");
    plant_names.emplace_back("bark08");
    plant_names.emplace_back("bark09");
    plant_names.emplace_back("bark10");
    plant_names.emplace_back("bark11");
    plant_names.emplace_back("bark12");
    plant_names.emplace_back("mossybark01");
    plant_names.emplace_back("mossybark02");
    plant_names.emplace_back("mossybark03");
    plant_names.emplace_back("mossybark04");
    plant_names.emplace_back("mossybark05");
    plant_names.emplace_back("palm01");
    plant_names.emplace_back("palm02");
    plant_names.emplace_back("palm03");
    plant_names.emplace_back("palm04");
    plant_names.emplace_back("palm05");
    plant_names.emplace_back("palm06");
    plant_names.emplace_back("palm07");
    plant_names.emplace_back("plant01");
    plant_names.emplace_back("plant02");
    plant_names.emplace_back("plant03");
    plant_names.emplace_back("plant05");
    plant_names.emplace_back("plant06");
    plant_names.emplace_back("plant07");
    std::vector<std::string> leaf_names;
    leaf_names.emplace_back("flower daffodil");
    leaf_names.emplace_back("flower daisie");
    leaf_names.emplace_back("flower daisy");
    leaf_names.emplace_back("flower dandelion");
    leaf_names.emplace_back("flower sunflower");
    leaf_names.emplace_back("leaf birch");
    leaf_names.emplace_back("leaf bush");
    leaf_names.emplace_back("leaf cabbage");
    leaf_names.emplace_back("leaf dandelion");
    leaf_names.emplace_back("leaf elm");
    leaf_names.emplace_back("leaf fern");
    leaf_names.emplace_back("leaf maple");
    leaf_names.emplace_back("leaf oak");
    leaf_names.emplace_back("leaf palm");
    leaf_names.emplace_back("leaf raspberry");
    leaf_names.emplace_back("leaf redcurrant");
    leaf_names.emplace_back("leaf tropical");
    leaf_names.emplace_back("leaf walnut");
    lod->materials.clear();
    auto* const model = lod->model.get();
    if (model == nullptr) {
        return true;
    }
    auto has_alpha_tested = false;
    if (lod->scene_object.get() == nullptr) {
        for (auto const& entry : model->materials) {
            has_alpha_tested = (static_cast<engine::Material*>(entry.get())->flags & alpha_tested_flags) != 0;
            if (has_alpha_tested) {
                break;
            }
        }
    }
    auto const material_total = static_cast<std::int32_t>(model->material_count());
    for (std::int32_t index = 0; index < material_total; ++index) {
        auto* const material = model->material_at(index);
        auto& element = lod->materials.emplace_back();
        element.material = engine::IntrusivePointer<engine::RefObject>::retained(material);
        if (material_is_used(model, material)) {
            element.is_used = true;
        }
        if (lod->scene_object.get() != nullptr) {
            continue;
        }
        if (has_alpha_tested) {
            if ((material->flags & cull_info_flag) == 0) {
                element.is_leaf = false;
                continue;
            }
            element.is_leaf = true;
            engine::log_verbose("Leaf has cull info\n");
            element.has_cull_info = true;
            auto const* text = "Leaf is single sided\n";
            if ((material->flags & double_sided_flag) != 0) {
                element.is_double_sided = true;
                text = "Leaf is double sided\n";
            }
            engine::log_verbose(text);
            continue;
        }
        if (!material->texture.text.empty()) {
            engine::FilePath name{material->texture.file_name()};
            name.remove_extension();
            engine::to_lower(name.text);
            std::string const key(name.text);
            if (contains_name(plant_names, key)) {
                element.is_leaf = false;
                continue;
            }
            if (contains_name(leaf_names, key)) {
                element.is_leaf = true;
                continue;
            }
        }
        std::string question("Is the material '");
        question.append(material->name);
        question.append("' an alpha-tested leaf material?");
        auto const buttons = LEAF_QUESTION_BUTTONS;
        auto const answer = engine::gui::MessageDialog::show_modal(title.c_str(), question.c_str(), &buttons);
        if (answer == engine::gui::DialogResult::answered_yes) {
            element.is_leaf = true;
            continue;
        }
        if (answer == engine::gui::DialogResult::cancelled) {
            return false;
        }
        element.is_leaf = false;
    }
    return true;
}

void TreeTool::randomize_leaf_colors(TreeItLod* lod) {
    if (static_cast<std::uint32_t>(settings.leaf_color_set) < 2) {
        return;
    }
    engine::PseudoNumberGeneratorMT19937 generator(0x1571);
    auto const palette_set = static_cast<std::uint32_t>(settings.leaf_color_set) - 3;
    std::int32_t color_count = 8;
    std::uint32_t const* palette = DEFAULT_PALETTE.data();
    if (palette_set < PALETTE_SET_COUNT) {
        color_count = PALETTE_COLOR_COUNTS[palette_set];
        palette = PALETTES[palette_set];
    }
    auto* const model = lod->model.get();
    for (auto* element = lod->materials.data(); element != lod->materials.data() + lod->materials.size(); ++element) {
        if (!element->is_leaf) {
            continue;
        }
        auto const mesh_total = static_cast<std::int32_t>(model->mesh_count());
        for (std::int32_t mesh_index = 0; mesh_index < mesh_total; ++mesh_index) {
            auto* const mesh = model->mesh_at(mesh_index)->as_standard_mesh();
            if (mesh == nullptr) {
                continue;
            }
            auto const entry_total = mesh->node_container()->face_count();
            if (entry_total < 1) {
                continue;
            }
            auto const vertices = material_vertices(mesh, entry_total, element->material.get());
            for (auto const vertex : vertices) {
                auto const fraction = static_cast<double>(generator.next()) / 4294967295.0;
                auto const value = fraction * static_cast<double>(color_count);
                auto const rounded = static_cast<std::int32_t>(value + (value < 0.0 ? -0x1.ffffffffffffcp-2 : 0.5));
                auto const choice = rounded > 0 ? std::min(rounded, color_count) : 0;
                std::uint32_t color = palette[choice];
                mesh->set_vertex_attribute(engine::MeshAttributeType::packed_color, 0, vertex, &color);
            }
        }
    }
}

void TreeItLod::analyze_tree_it_vertex_colors() {
    auto* const lod_model = model.get();
    for (auto* element = materials.data(); element != materials.data() + materials.size(); ++element) {
        if (!element->is_leaf) {
            continue;
        }
        auto const mesh_total = static_cast<std::int32_t>(lod_model->mesh_count());
        for (std::int32_t mesh_index = 0; mesh_index < mesh_total; ++mesh_index) {
            auto* const mesh = lod_model->mesh_at(mesh_index)->as_standard_mesh();
            if (mesh == nullptr) {
                continue;
            }
            auto const entry_total = mesh->node_container()->face_count();
            if (entry_total < 1) {
                continue;
            }
            auto const vertices = material_vertices(mesh, entry_total, element->material.get());
            auto first = true;
            for (auto const vertex : vertices) {
                std::uint32_t color = 0;
                if (!mesh->get_vertex_attribute(engine::MeshAttributeType::packed_color, 0, vertex, &color)) {
                    continue;
                }
                element->has_vertex_color = true;
                if (first) {
                    element->vertex_color = color;
                    first = false;
                    element->uniform_vertex_color = true;
                    continue;
                }
                first = false;
                if (element->vertex_color != color) {
                    element->uniform_vertex_color = false;
                }
            }
        }
        if (!element->has_vertex_color) {
            continue;
        }
        if (!element->uniform_vertex_color) {
            continue;
        }
        element->neutral_vertex_color = true;
        auto const color = element->vertex_color;
        if (color == 0xff000000 || color == 0xff7f7f7f || color == 0xff808080) {
            continue;
        }
        element->neutral_vertex_color = false;
    }
}

void TreeTool::recompute_tree_it_normals(engine::StandardMesh* mesh, engine::RefObject* material) {
    auto const entry_total = mesh->node_container()->face_count();
    if (entry_total <= 0) {
        return;
    }
    auto const collected = collect_material_triangles(mesh, material, entry_total);
    if (collected.triangles.empty() || collected.vertices.empty()) {
        return;
    }
    auto const vertex_total = mesh->get_vertex_count();
    std::vector<engine::Vector3<float>> normals(static_cast<std::size_t>(static_cast<std::int64_t>(vertex_total)));
    for (auto const triangle : collected.triangles) {
        auto* const entry = mesh->node_container()->face(triangle);
        engine::Vector3<float> first;
        engine::Vector3<float> second;
        engine::Vector3<float> third;
        mesh->get_vertex_position(entry->vertices[0], &first);
        mesh->get_vertex_position(entry->vertices[1], &second);
        mesh->get_vertex_position(entry->vertices[2], &third);
        engine::Vector3<float> const left{.x = second.x - third.x, .y = second.y - third.y, .z = second.z - third.z};
        engine::Vector3<float> const right{.x = second.x - first.x, .y = second.y - first.y, .z = second.z - first.z};
        engine::Vector3<float> normal;
        engine::cross_dispatched(left, right, normal);
        for (auto const corner : entry->vertices) {
            auto& sum = normals[static_cast<std::size_t>(static_cast<std::int64_t>(corner))];
            sum.x = normal.x + sum.x;
            sum.y = normal.y + sum.y;
            sum.z = normal.z + sum.z;
        }
    }
    for (auto& normal : normals) {
        auto const length = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
        if (length < 0x1p-22f) {
            normal.x = 0.0f;
            normal.y = 0.0f;
            normal.z = 0.0f;
            continue;
        }
        auto const inverse = 1.0f / length;
        normal.x = normal.x * inverse;
        normal.y = normal.y * inverse;
        normal.z = normal.z * inverse;
    }
    for (auto const vertex_index : collected.vertices) {
        engine::Vertex vertex;
        mesh->get_vertex(vertex_index, &vertex);
        vertex.normal = normals[static_cast<std::size_t>(static_cast<std::int64_t>(vertex_index))];
        mesh->set_vertex(vertex_index, vertex);
    }
}

bool TreeTool::process_mesh(TreeItLod* lod, TreeItLod* lods, engine::StandardMesh* mesh, std::int32_t lod_index) {
    for (auto& element : lods[0].materials) {
        if (!element.is_leaf) {
            continue;
        }
        for (auto const& candidate_reference : lod->model->materials) {
            auto* const candidate = static_cast<engine::Material*>(candidate_reference.get());
            auto* const base = static_cast<engine::Material*>(element.material.get());
            if (lod_index != 0) {
                if (base->name != candidate->name) {
                    continue;
                }
            } else if (base != candidate) {
                continue;
            }
            if (mesh->has_opposite_triangle(candidate)) {
                mesh->delete_doubled_faces(candidate, true);
                mesh->remove_unreferenced_vertices();
                mesh->reorder_vertices_by_first_use();
                candidate->flags |= double_sided_flag;
            }
            if (settings.recompute_normals) {
                recompute_tree_it_normals(mesh, candidate);
            }
            if ((candidate->flags & double_sided_flag) != 0) {
                continue;
            }
            auto apply = false;
            if (element.has_cull_info) {
                if (element.is_double_sided) {
                    engine::log_verbose("Automatically making double sided...\n");
                    apply = true;
                } else if (lod_index != 0) {
                    apply = element.made_double_sided;
                }
            } else if (lod_index != 0) {
                apply = element.made_double_sided;
            } else {
                std::string question("The material '");
                question.append(candidate->name);
                question.append("' might be single sided, should it be made double sided?");
                auto const buttons = LEAF_QUESTION_BUTTONS;
                auto const answer = engine::gui::MessageDialog::show_modal(title.c_str(), question.c_str(), &buttons);
                if (answer == engine::gui::DialogResult::answered_yes) {
                    apply = true;
                } else if (answer == engine::gui::DialogResult::cancelled) {
                    return false;
                }
            }
            if (apply) {
                candidate->flags |= double_sided_flag;
                element.made_double_sided = true;
            }
        }
    }
    return true;
}

bool TreeTool::process_lod_meshes(TreeItLod* lod, TreeItLod* lods, std::int32_t lod_index) {
    auto const mesh_total = static_cast<std::int32_t>(lod->model->mesh_count());
    for (std::int32_t index = 0; index < mesh_total; ++index) {
        auto* const mesh = lod->model->mesh_at(index)->as_standard_mesh();
        if (mesh == nullptr) {
            continue;
        }
        if (!process_mesh(lod, lods, mesh, lod_index)) {
            return false;
        }
    }
    return true;
}

bool TreeTool::check_tree_it_lod_compatibility(engine::JobState* job, TreeItLod* lods, std::int32_t count) {
    if (count == 0) {
        return true;
    }
    if (count < 2) {
        return true;
    }
    auto* const highest = lods[0].model.get();
    for (std::int32_t lod_index = 1; lod_index != count; ++lod_index) {
        auto* const model = lods[lod_index].model.get();
        auto const material_total = static_cast<std::int32_t>(model->material_count());
        for (std::int32_t index = 0; index < material_total; ++index) {
            auto* const material = model->material_at(index);
            auto const highest_total = static_cast<std::int32_t>(highest->material_count());
            auto found = false;
            for (std::int32_t other_index = 0; other_index < highest_total; ++other_index) {
                if (material->name == highest->material_at(other_index)->name) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                job->add_error("LOD has material name not present in highest LOD. LOD is not compatible with highest LOD.");
                return false;
            }
        }
        auto const mesh_total = static_cast<std::int32_t>(model->mesh_count());
        for (std::int32_t index = 0; index < mesh_total; ++index) {
            auto* const mesh = model->mesh_at(index);
            auto const highest_total = static_cast<std::int32_t>(highest->mesh_count());
            auto found = false;
            for (std::int32_t other_index = 0; other_index < highest_total; ++other_index) {
                if (mesh->name == highest->mesh_at(other_index)->name) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                job->add_error("LOD has mesh name not present in highest LOD. LOD is not compatible with highest LOD.");
                return false;
            }
        }
    }
    return true;
}

namespace {

constexpr std::int32_t optimize_flags = 4;
constexpr std::int32_t load_mode = 4;
constexpr std::uint16_t SPRITE_VIEW_COUNT = 8;
constexpr auto UNIT_SCALE = 1.0f;
constexpr std::size_t LOD_TOTAL = 3;

struct LodScope {
    std::array<TreeItLod, LOD_TOTAL> value;
};

}

std::string TreeTool::lowered_extension(engine::FilePath const& path) {
    auto extension = path.extension();
    engine::to_lower(extension);
    return extension;
}

bool TreeTool::output_folder_accepted() {
    auto const& folder = settings.output_folder;
    if (folder.text.empty()) {
        report_message("Output folder needs to be set.");
        return false;
    }
    if (!engine::File::path_exists(folder)) {
        report_message("The output folder is not existing.");
        return false;
    }
    if (!engine::File::path_is_directory(folder)) {
        report_message("The output folder is not a folder.");
        return false;
    }
    for (auto entry = engine::System::find_files(folder, "*", true); entry != nullptr; entry = entry->get_next()) {
        if (entry->hidden) {
            continue;
        }
        std::string question("The output folder:\n");
        question.append(folder.text);
        question.append("\nis not empty.\nShould all existing files be deleted?");
        auto const buttons = engine::gui::MessageDialogFlag::yes_no_cancel | engine::gui::MessageDialogFlag::warning_icon;
        auto const answer = engine::gui::MessageDialog::show_modal(title.c_str(), question.c_str(), &buttons);
        if (answer == engine::gui::DialogResult::cancelled) {
            return false;
        }
        if (answer == engine::gui::DialogResult::answered_yes) {
            engine::System::remove_directory(folder, true, true);
            engine::System::create_directory(folder);
        }
        break;
    }
    return true;
}

void TreeTool::collect_scene_object_files(engine::JobState& job, TreeItLod* lod, TreeToolCopyList* copies) {
    if (auto* const model = lod->model.get(); model != nullptr) {
        for (auto const& material_reference : model->materials) {
            engine::FilePath texture(static_cast<engine::Material*>(material_reference.get())->texture);
            if (texture.text.empty()) {
                continue;
            }
            if (texture.text[0] != '/') {
                engine::FilePath resolved(model->source_path);
                if (!resolved.append_path(texture)) {
                    continue;
                }
                texture.assign(resolved);
            }
            copies->add(texture);
        }
    }
    auto const& data = lod->scene_object->data;
    if (data.preview_path.text.empty()) {
        return;
    }
    copies->add(data.preview_path);
    for (auto const& entry : data.files) {
        if (copies->add(entry.second)) {
            copies->add_material_textures(job, entry.second);
        }
    }
}

std::int32_t TreeTool::load_kept_lods(engine::JobState& job, TreeItLod* lods) {
    auto const* const scene_object = lods[0].scene_object.get();
    std::int32_t count = 1;
    engine::SceneLoadOptions options;
    options.lightwave_option = true;
    for (auto const& lod : scene_object->data.lods) {
        if (count == static_cast<std::int32_t>(LOD_TOTAL)) {
            break;
        }
        auto& kept = lods[count];
        kept.model = engine::load_scene_model(job, lod.path, lods[0].model->source_path, &options);
        if (kept.model == nullptr) {
            break;
        }
        auto const base = engine::load_scene_model(job, scene_object->data.model_path, lods[0].model->source_path, &options);
        if (base == nullptr) {
            break;
        }
        for (auto index = static_cast<std::int32_t>(base->mesh_count()) - 1; index >= 0; --index) {
            auto const mesh = base->mesh_reference(index);
            auto found = false;
            kept.model->for_each_mesh([&](engine::MeshBase& candidate) {
                if (candidate.name == mesh->name) {
                    found = true;
                }
            });
            if (found) {
                base->remove_mesh(index);
            }
        }
        if (base->has_meshes()) {
            engine::log_notice("Yes has meshes\n");
            base->for_each_mesh([](engine::MeshBase& mesh) { engine::log_notice("  %s\n", mesh.name.c_str()); });
            kept.model->append_model(base.get());
        }
        kept.path.assign(lod.path);
        ++count;
    }
    return count;
}

void TreeTool::use_tool() {
    engine::JobState job;
    TreeToolCopyList copies;
    auto& lod_paths = settings.lod_paths;
    if (lod_paths[0].text.empty() || !engine::File::path_exists(lod_paths[0]) || engine::File::path_is_directory(lod_paths[0])) {
        report_message("LOD 0 needs to be set.");
        return;
    }
    if (!output_folder_accepted()) {
        return;
    }
    auto const is_nl2sco = settings.mode == TreeToolMode::nl2sco;
    auto const extension = lowered_extension(lod_paths[0]);
    if (is_nl2sco && extension != ".nl2sco") {
        report_message("Unsupported file format. Needs to be .nl2sco");
        return;
    }
    if (!is_nl2sco && extension != ".dbo") {
        report_message("Unsupported file format. Needs to be .dbo");
        return;
    }
    LodScope lod_scope;
    auto* const lods = lod_scope.value.data();
    lods[0].path.assign(lod_paths[0]);
    auto const lod1_set = !lod_paths[1].text.empty();
    auto const lod2_set = !lod_paths[2].text.empty();
    std::int32_t lod_count = 1;
    if (is_nl2sco) {
        if (lod1_set || lod2_set) {
            report_message("LOD 1 and LOD 2 must not be set in NL2SCO mode.");
            return;
        }
    } else {
        if (!lod1_set && lod2_set) {
            report_message("LOD 1 needs to be set if LOD 2 is set, too.");
            return;
        }
        if (lod1_set) {
            if (lowered_extension(lod_paths[1]) != ".dbo") {
                report_message("All selected LODs must have the same file format.");
                return;
            }
            lods[1].path.assign(lod_paths[1]);
        }
        if (lod2_set) {
            if (lowered_extension(lod_paths[2]) != ".dbo") {
                report_message("All selected LODs must have the same file format.");
                return;
            }
            lods[2].path.assign(lod_paths[2]);
        }
        lod_count = validate_lods();
        if (lod_count == 0) {
            return;
        }
    }
    copies.source_directory.assign(lods[0].path);
    copies.source_directory.reduce_to_directory();
    copies.target_directory.assign(settings.output_folder);
    std::array<engine::FilePath, LOD_TOTAL> output_paths;
    std::string mesh_name("mesh");
    if (is_nl2sco) {
        std::uint8_t const load_request_flag = NLSceneObject::request_flag_double_sided_materials;
        {
            auto created = NLSceneObject::create(lods[0].path, nullptr, load_mode, nullptr, &load_request_flag);
            lods[0].scene_object = std::move(created);
        }
        if (!lods[0].scene_object.get()->initialize(&job)) {
            return;
        }
        auto* const archive_model = lods[0].scene_object->archive_model();
        if (lods[0].model.get() != archive_model) {
            lods[0].model = engine::IntrusivePointer<engine::Model>::retained(archive_model);
        }
        collect_scene_object_files(job, &lods[0], &copies);
    } else {
        for (std::int32_t index = 0; index != lod_count; ++index) {
            auto file = engine::open_file(lods[index].path);
            if (file == nullptr) {
                job.add_error("Cannot find file");
                return;
            }
            engine::ModelLoader loader;
            loader.verbose = true;
            lods[index].dbo = engine::dboformat::Loader().read(&loader, &job, file.get());
            if (lods[index].dbo == nullptr) {
                job.add_error("Cannot open file");
                return;
            }
            engine::FilePath directory(lods[index].path);
            directory.reduce_to_directory();
            engine::DboModelOptions const options{.recompute_missing_normals = true,
                                                .read_back_vertices = true,
                                                .pack_vertex_attribute = true,
                                                .alpha_from_vector_length = true,
                                                .alpha_blended_transparency = true};
            auto model = lods[index].dbo->convert(&job, &directory, &options);
            lods[index].model.reset(model.release_ownership());
            if (lods[index].model == nullptr) {
                job.add_error("Cannot decode file");
                return;
            }
            auto const material_total = static_cast<std::int32_t>(lods[index].model->material_count());
            for (std::int32_t material_index = 0; material_index < material_total; ++material_index) {
                auto material = lods[index].model->material_reference(material_index);
                auto* const entry = static_cast<engine::Material*>(material.get());
                std::string name(entry->name);
                name.append("_");
                name.append((entry->flags & double_sided_flag) == 0 ? "0" : "1");
                name.append((entry->flags & cull_info_flag) == 0 ? "0" : "1");
                entry->set_name(name);
            }
        }
    }
    auto sprite_name = make_sprite_material_name(lods, lod_count);
    if (lods[0].model == nullptr) {
        return;
    }
    if (!is_nl2sco) {
        for (std::int32_t index = 0; index != lod_count; ++index) {
            if (!classify_materials(&lods[index])) {
                return;
            }
            randomize_leaf_colors(&lods[index]);
            lods[index].analyze_tree_it_vertex_colors();
        }
    } else if (settings.keep_current_lods && lods[0].scene_object.get() != nullptr && !lods[0].scene_object->data.lods.empty()) {
        lod_count = load_kept_lods(job, lods);
    }
    auto matrix = engine::Matrix4x3rm<float>::identity();
    auto has_transform = is_nl2sco;
    if (has_transform && lods[0].scene_object.get() != nullptr) {
        matrix = lods[0].scene_object->transform;
        has_transform = !matrix.is_identity();
    }
    auto const* const transform = has_transform ? &matrix : nullptr;
    for (std::int32_t index = 0; index < lod_count; ++index) {
        auto* const model = lods[index].model.get();
        if (model == nullptr) {
            continue;
        }
        std::int32_t flags = optimize_flags;
        model->optimize_meshes(&flags, transform);
        model->merge_meshes();
        if (model->has_meshes()) {
            model->mesh_at(0)->set_name(mesh_name);
        }
    }
    if (!check_tree_it_lod_compatibility(&job, lods, lod_count)) {
        return;
    }
    for (std::int32_t index = 0; index != lod_count; ++index) {
        if (!is_nl2sco) {
            if (!process_lod_meshes(&lods[index], lods, index)) {
                return;
            }
        }
        engine::FilePath name(lods[index].path);
        name.reduce_to_file_name();
        name.remove_extension();
        if (is_nl2sco) {
            name.append("_generated");
        }
        name.append(".gltf");
        output_paths[index].assign(settings.output_folder);
        output_paths[index].append_path(name);
        auto attributes = engine::GltfExportAttribute{};
        if (!is_nl2sco && settings.leaf_color_set != 0) {
            attributes |= engine::GltfExportAttribute::second_color;
        }
        auto has_color = !is_nl2sco;
        auto needs_second_texture_coordinates = false;
        auto* const exported_model = lods[index].model.get();
        auto const mesh_total = static_cast<std::int32_t>(exported_model->mesh_count());
        for (std::int32_t mesh_index = 0; mesh_index < mesh_total; ++mesh_index) {
            auto* const mesh = exported_model->mesh_at(mesh_index);
            auto const vertex_total = mesh->get_vertex_count();
            for (std::int32_t vertex_index = 0; vertex_index < vertex_total; ++vertex_index) {
                engine::Vertex vertex;
                mesh->get_vertex(static_cast<std::uint32_t>(vertex_index), &vertex);
                if (vertex.texture_coordinates[1].x != 0.0f || vertex.texture_coordinates[1].y != 0.0f) {
                    needs_second_texture_coordinates = true;
                }
                if (vertex.color != 0) {
                    has_color = true;
                }
            }
        }
        if (has_color) {
            attributes |= engine::GltfExportAttribute::color;
        }
        if (needs_second_texture_coordinates) {
            attributes |= engine::GltfExportAttribute::second_texture_coordinates;
        }
        auto asset = engine::convert_model_to_gltf(job, lods[index].model.get(), attributes);
        if (!asset) {
            job.add_error("Cannot convert to glTF");
            return;
        }
        asset->save(job, output_paths[index], false);
    }
    if (is_nl2sco) {
        generate_from_nl2sco(job, lod_count, output_paths, &mesh_name, &sprite_name, &copies);
        return;
    }
    engine::FilePath generated;
    {
        WaitCursorScope wait_cursor(engine::gui::is_initialized());
        engine::FilePath sprite_model;
        engine::FilePath sprite_material;
        if (settings.generate_sprite) {
            engine::FilePath preview_model;
            engine::FilePath preview_material;
            generated = generate_nl2sco(&job, true, lods, lod_count, output_paths.data(), &preview_model, &preview_material, &sprite_name, &copies);
            if (!generated.text.empty()) {
                copies.copy();
                engine::FilePath base_path(generated);
                base_path.remove_extension();
                auto files = generate_sprites(&job, &generated, &base_path, &mesh_name, &sprite_name);
                sprite_model = std::move(files.model);
                sprite_material = std::move(files.material);
            }
        }
        generated = generate_nl2sco(&job, false, lods, lod_count, output_paths.data(), &sprite_model, &sprite_material, &sprite_name, &copies);
        copies.copy();
    }
    if (!generated.text.empty()) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
        engine::gui::MessageDialog::show_modal(title.c_str(), "Success!", &buttons);
    }
}

void TreeTool::generate_from_nl2sco(engine::JobState& job, std::int32_t lod_count, std::array<engine::FilePath, 3> const& output_paths,
                                    std::string* mesh_name, std::string* sprite_name, TreeToolCopyList* copies) {
    if (!settings.generate_sprite) {
        report_message("The .nlsco requires the sprite generation to be enabled.");
        return;
    }
    WaitCursorScope wait_cursor(engine::gui::is_initialized());
    auto const& lod_paths = settings.lod_paths;
    engine::FilePath nl2sco_path;
    engine::FilePath base_path;
    nl2sco_path.assign(settings.output_folder);
    {
        engine::FilePath const name{lod_paths[0].file_name()};
        nl2sco_path.append_path(name);
    }
    nl2sco_path.remove_extension();
    nl2sco_path.append("_generated.nl2sco");
    base_path.assign(settings.output_folder);
    {
        engine::FilePath const name{nl2sco_path.file_name()};
        base_path.append_path(name);
    }
    base_path.remove_extension();
    auto const saved_scale = settings.scale;
    settings.scale = UNIT_SCALE;
    engine::FilePath source_directory(lod_paths[0]);
    source_directory.reduce_to_directory();
    SceneObjectData source;
    source.load(job, lod_paths[0], false);
    SceneObjectData target;
    target.model_path.assign(output_paths[0]);
    target.files = source.files;
    for (auto& entry : target.files) {
        relocate_to_folder(entry.second, source_directory, settings.output_folder);
    }
    target.description = source.description;
    target.preview_path.assign(source.preview_path);
    relocate_to_folder(target.preview_path, source_directory, settings.output_folder);
    target.save(job, nl2sco_path);
    copies->copy();
    auto sprite_files = generate_sprites(&job, &nl2sco_path, &base_path, mesh_name, sprite_name);
    if (!sprite_files.model.text.empty()) {
        auto lod_distance = 40.0f;
        for (std::int32_t index = 1; index < lod_count; ++index) {
            if (output_paths[index].text.empty()) {
                continue;
            }
            target.lods.emplace_back();
            auto& kept_lod = target.lods.back();
            kept_lod.path.assign(output_paths[index]);
            kept_lod.distance = lod_distance;
            lod_distance += 60.0f;
        }
        target.lods.emplace_back();
        auto& sprite_lod = target.lods.back();
        sprite_lod.path.assign(sprite_files.model);
        sprite_lod.distance = 160.0f;
        auto flags = target.flags;
        constexpr auto copied_flags = scene_object_flags::LOCK_ON_TERRAIN | scene_object_flags::CUSTOM_UNIFORM_SCALE | scene_object_flags::RANDOM_ROTATION_X | scene_object_flags::RANDOM_ROTATION_Y |
                                      scene_object_flags::RANDOM_ROTATION_Z | scene_object_flags::RANDOM_SCALE_X | scene_object_flags::RANDOM_SCALE_Y | scene_object_flags::RANDOM_SCALE_Z |
                                      scene_object_flags::UNIFORM_RANDOM_SCALE;
        flags = (flags & ~(copied_flags | scene_object_flags::LOD_FADING)) | (source.flags & copied_flags);
        target.random_scale_variation = source.random_scale_variation;
        target.random_rotation_variation = source.random_rotation_variation;
        flags = flags | scene_object_flags::LOD_FADING;
        target.flags = flags;
        target.files["spritemat"].assign(sprite_files.material);
        target.top_view = std::make_unique<SceneObjectTopView>(
            SceneObjectTopView{.angle_limit = 45.0f, .view_count = SPRITE_VIEW_COUNT, .enabled = settings.with_top_view});
        if (settings.auto_plant) {
            target.autoplant_spacing_distance = UNIT_SCALE;
            target.autoplant_spacing_jitter = 0.32f;
            auto const autoplant_distance = target.autoplant_spacing_distance;
            target.flags = target.flags | scene_object_flags::AUTOPLANT | scene_object_flags::LOD_FADING_OUT_DIRECT;
            target.clips.emplace_back();
            auto& clip = target.clips.back();
            clip.whole_model = 1;
            auto const lod_distance = sprite_lod.distance + 1.0f;
            auto const scaled_distance = autoplant_distance * 40.0f;
            clip.distance = lod_distance < scaled_distance ? scaled_distance : lod_distance;
            clip.fade_distance_factor = UNIT_SCALE;
        }
        target.flags = target.flags | scene_object_flags::PRIVATE_OBJECT;
        target.save(job, nl2sco_path);
    }
    settings.scale = saved_scale;
}

namespace {
constexpr std::array<char const*, 4> STEM_TEXTS = {"result = mul(tex0, 0.8);\n", "result = mul(tex0, 0.6);\n", "result = mul(tex0, 0.5);\n",
                                                   "result = mul(tex0, 0.4);\n"};

constexpr auto RANDOM_SCALE_VALUE = 0.15f;

constexpr std::uint32_t leaf_extended_options = 0x8;

constexpr std::uint32_t sprite_extended_options = 0x40;

constexpr std::uint16_t leaf_texture_flags = 0x30;

constexpr std::uint16_t dx_normal_texture_flag = 0x80;
}

bool TreeToolCopyList::add(engine::FilePath const& file) {
    if ((file.text.empty() || file.text[0] != '/') && file.protocol_separator() != -1) {
        return false;
    }
    if (file.text.empty() || file.text[0] != '/') {
        engine::log_warning("Relative file specified: %s\n", file.text.c_str());
        return false;
    }
    if (!engine::File::path_exists(file)) {
        engine::log_warning("File not existing: %s\n", file.text.c_str());
        return false;
    }
    engine::FilePath relative;
    if (!source_directory.relative_path_to(file, relative, false)) {
        engine::log_warning("Cannot create rel path for %s (SrcFolder: %s)\n", file.text.c_str(), source_directory.text.c_str());
        return false;
    }
    for (auto const& existing : files) {
        if (existing.compare_case_insensitive(relative) == 0) {
            return false;
        }
    }
    files.push_back(relative);
    return true;
}

void TreeToolCopyList::add_material_textures(engine::JobState& job, engine::FilePath const& material_path) {
    auto program = engine::make_shader_program();
    if (!program->load(job, material_path)) {
        return;
    }
    for (std::int32_t index = 0; index < program->tex_unit_count; ++index) {
        for (auto const& map : program->tex_unit(index)->files) {
            add(map);
        }
    }
}

void TreeToolCopyList::copy() {
    engine::JobState job;
    engine::FilePath source;
    engine::FilePath target;
    engine::FilePath directory;
    for (auto const& file : files) {
        source.assign(source_directory);
        source.append_path(file);
        target.assign(target_directory);
        target.append_path(file);
        directory.assign(target);
        directory.reduce_to_directory();
        if (!engine::File::path_exists(directory)) {
            engine::create_directory_recursive(job, directory);
        }
        engine::copy_file(job, source, target);
    }
    files.clear();
}

void TreeTool::relocate_to_folder(engine::FilePath& path, engine::FilePath const& source_directory, engine::FilePath const& target_directory) {
    engine::FilePath relative;
    if (source_directory.relative_path_to(path, relative, false)) {
        target_directory.resolve_relative(relative, path);
    }
}

engine::FilePath TreeTool::resolve_texture(engine::FilePath const& texture, engine::FilePath const& source_directory, TreeToolCopyList* copies) const {
    engine::FilePath source(texture);
    engine::FilePath mapped(texture);
    if ((mapped.text.empty() || mapped.text[0] != '/') && mapped.protocol_separator() == -1) {
        engine::FilePath combined(settings.output_folder);
        combined.append_path(mapped);
        mapped.swap(combined);
        combined.assign(source_directory);
        combined.append_path(source);
        source.swap(combined);
    }
    copies->add(source);
    return mapped;
}

void TreeTool::set_deform_stage(engine::ShaderProgram* program, engine::DeformVerticesType type, float distance) {
    program->set_deform_vertices_stage_count(1);
    auto& stage = program->deform_vertices_stages[0];
    stage.reset();
    stage.type = type;
    stage.parameters[0] = distance;
    stage.parameters[1] = 1.0f;
}

engine::FilePath TreeTool::generate_nl2sco(engine::JobState* job, bool without_sprites, TreeItLod* lods, std::int32_t lod_count,
                                                 engine::FilePath* output_paths, engine::FilePath* sprite_model, engine::FilePath* sprite_material,
                                                 std::string* sprite_name, TreeToolCopyList* copies) {
    engine::FilePath result;
    auto& settings = this->settings;
    auto const is_nl2sco = settings.mode == TreeToolMode::nl2sco;
    auto const sprite_model_present = !sprite_model->text.empty();
    auto const lod_fading = lod_count >= 2 || sprite_model_present;
    engine::FilePath base_path;
    engine::FilePath source_directory(settings.lod_paths[0]);
    source_directory.reduce_to_directory();
    {
        engine::FilePath file_name(output_paths[0]);
        file_name.reduce_to_file_name();
        base_path.assign(settings.output_folder);
        base_path.append_path(file_name);
    }
    base_path.remove_extension();
    engine::FilePath nl2sco_path = base_path;
    if (is_nl2sco) {
        nl2sco_path.append("_generated");
    }
    nl2sco_path.append(".nl2sco");
    SceneObjectData data;
    if (!is_nl2sco) {
        data.base_scale = {settings.scale, settings.scale, settings.scale};
    }
    data.flags |= scene_object_flags::LOCK_ON_TERRAIN | scene_object_flags::ALLOW_ROTATION | scene_object_flags::ALLOW_SCALE | scene_object_flags::CUSTOM_UNIFORM_SCALE;
    float far_distance = 1000.0f;
    float lod_distance = 40.0f;
    if (without_sprites) {
        data.model_path.assign(output_paths[static_cast<std::uint32_t>(lod_count - 1)]);
    } else {
        data.model_path.assign(output_paths[0]);
        data.flags = (data.flags & ~scene_object_flags::LOD_FADING) | (lod_fading ? scene_object_flags::LOD_FADING : 0);
        data.random_rotation_variation.y = 360.0f;
        data.random_scale_variation = {RANDOM_SCALE_VALUE, RANDOM_SCALE_VALUE, RANDOM_SCALE_VALUE};
        data.flags |= scene_object_flags::RANDOM_ROTATION_Y | scene_object_flags::RANDOM_SCALE_X | scene_object_flags::RANDOM_SCALE_Y | scene_object_flags::RANDOM_SCALE_Z | scene_object_flags::UNIFORM_RANDOM_SCALE;
        for (std::int32_t index = 1; index != lod_count; ++index) {
            data.lods.emplace_back();
            auto& lod = data.lods.back();
            lod.path.assign(output_paths[index]);
            lod.distance = lod_distance;
            lod_distance += 60.0f;
        }
        if (sprite_model_present) {
            data.lods.emplace_back();
            auto& sprite_lod = data.lods.back();
            sprite_lod.path.assign(*sprite_model);
            far_distance = lod_distance < 160.0f ? 160.0f : lod_distance;
            sprite_lod.distance = far_distance;
            data.top_view = std::make_unique<SceneObjectTopView>(
                SceneObjectTopView{.angle_limit = 45.0f, .view_count = SPRITE_VIEW_COUNT, .enabled = settings.with_top_view});
            if (!sprite_material->text.empty()) {
                data.files.try_emplace(*sprite_name, *sprite_material);
            }
        }
        if (settings.auto_plant) {
            data.autoplant_spacing_distance = 1.0f;
            data.autoplant_spacing_jitter = 0.32f;
            data.flags |= scene_object_flags::AUTOPLANT | scene_object_flags::LOD_FADING_OUT_DIRECT;
            data.clips.emplace_back();
            auto& clip = data.clips.back();
            clip.whole_model = 1;
            auto const minimum = lod_distance + 1.0f;
            auto const spacing_limit = data.autoplant_spacing_distance * 40.0f;
            clip.distance = minimum < spacing_limit ? spacing_limit : minimum;
        }
    }
    std::int32_t material_index = 0;
    for (auto& material : lods->materials) {
        if (material.is_used == 0) {
            continue;
        }
        engine::FilePath material_path = base_path;
        material_path.append(std::to_string(material_index).c_str());
        material_path.append(".nl2mat");
        auto program = engine::make_shader_program();
        auto* const material_object = static_cast<engine::Material*>(material.material.get());
        auto const is_leaf = material.is_leaf;
        bool clamp = false;
        bool constant_lighting = false;
        bool normal_maps = true;
        if (is_leaf != 0) {
            clamp = settings.leaf_texture_wrap == 0;
            if (settings.lighting_mode == TreeToolLightingMode::simple) {
                program->set_color_from_constant_lighting();
                constant_lighting = true;
                normal_maps = false;
            } else if (settings.lighting_mode == TreeToolLightingMode::basic) {
                program->set_color_from_standard_lighting();
                normal_maps = false;
            } else {
                program->set_color_from_standard_lighting();
            }
        } else {
            program->set_color_from_standard_lighting();
        }
        auto const specular = constant_lighting ? 0.0f : 1.0f;
        program->diffuse_color = {1.0f, 1.0f, 1.0f};
        program->specular_color = {specular, specular, specular};
        program->options |= engine::ShaderProgramOption::custom_material;
        program->shininess = 42.0f;
        auto* const base_unit = program->tex_unit(0);
        if (material_object->texture.text.empty()) {
            base_unit->set_color_map(-1);
        } else {
            base_unit->set_map(resolve_texture(material_object->texture, source_directory, copies));
        }
        base_unit->set_tc_gen_base();
        if (is_leaf != 0 && !settings.alpha_blending) {
            base_unit->texture_flags |= leaf_texture_flags;
        }
        if (clamp) {
            base_unit->wrap_mode = engine::WrapMode::clamp;
        }
        std::int32_t roughness_unit = -1;
        std::int32_t normal_unit = -1;
        if (normal_maps) {
            engine::FilePath texture = material_object->texture;
            if ((texture.text.empty() || texture.text[0] != '/') && texture.protocol_separator() == -1) {
                engine::FilePath combined(source_directory);
                combined.append_path(texture);
                texture.swap(combined);
            }
            {
                engine::FilePath normal = texture;
                normal.remove_extension();
                normal.append("_n.png");
                if (!engine::File::path_exists(normal)) {
                    normal.assign(texture);
                    normal.remove_extension();
                    normal.append("_Normal.png");
                }
                if (engine::File::path_exists(normal)) {
                    engine::FilePath mapped(settings.output_folder);
                    mapped.append_path(engine::FilePath{normal.file_name()});
                    copies->add(normal);
                    auto* const normal_texture = program->add_tex_unit(&normal_unit);
                    normal_texture->set_map(mapped);
                    normal_texture->set_tc_gen_base();
                    normal_texture->set_bump_normal_gloss();
                    if (settings.dx_normal_map) {
                        normal_texture->texture_flags |= dx_normal_texture_flag;
                    }
                    if (clamp) {
                        normal_texture->wrap_mode = engine::WrapMode::clamp;
                    }
                    program->set_color_from_bump_lighting();
                }
            }
            engine::FilePath roughness = texture;
            roughness.remove_extension();
            roughness.append("_s.png");
            if (!engine::File::path_exists(roughness)) {
                roughness.assign(texture);
                roughness.remove_extension();
                roughness.append("_Roughness.png");
            }
            if (engine::File::path_exists(roughness)) {
                engine::FilePath mapped(settings.output_folder);
                mapped.append_path(engine::FilePath{roughness.file_name()});
                copies->add(roughness);
                auto* const roughness_texture = program->add_tex_unit(&roughness_unit);
                roughness_texture->set_map(mapped);
                roughness_texture->set_tc_gen_base();
                if (clamp) {
                    roughness_texture->wrap_mode = engine::WrapMode::clamp;
                }
                program->set_color_from_bump_lighting();
            }
        }
        program->shader_core.assign("// Generated by ");
        program->shader_core.append(title);
        program->shader_core.append("\n");
        program->options |= engine::ShaderProgramOption::linear_shading;
        if (is_leaf != 0) {
            if (settings.alpha_blending) {
                program->set_transparency();
            } else {
                program->set_cutout(0.5f);
            }
            program->options |= engine::ShaderProgramOption::non_solid;
            if (settings.subsurface_scattering) {
                program->extended_options |= leaf_extended_options;
            }
            if (!without_sprites) {
                set_deform_stage(program.get(), engine::DeformVerticesType::tree_it_leaf, far_distance);
            }
            auto colored = false;
            if (settings.leaf_color_set != 0 && material.has_vertex_color != 0 &&
                (material.uniform_vertex_color == 0 || material.neutral_vertex_color == 0)) {
                std::int32_t blend_unit = 0;
                auto* const blend = program->add_tex_unit(&blend_unit);
                blend->set_forward_tex_coord();
                blend->set_tc_gen_color_map1();
                program->shader_core.append("tmp0 = add(tex0, tex");
                program->shader_core.append(std::to_string(blend_unit));
                program->shader_core.append(");\n");
                program->shader_core.append("tmp0 = sub(tmp0, 0.5);\n");
                program->shader_core.append("result.rgb = saturate(tmp0);\n");
                colored = true;
            }
            auto const threshold = settings.alpha_threshold;
            if (settings.alpha_blending || threshold == 0.5f) {
                program->shader_core.append(colored ? "result.a = tex0;\n" : "result = tex0;\n");
            } else {
                if (!colored) {
                    program->shader_core.append("result.rgb = tex0;\n");
                }
                if (threshold <= 0.0f) {
                    program->shader_core.append("result.a = 1;\n");
                } else if (threshold >= 1.0f) {
                    program->shader_core.append("result.a = 0;\n");
                } else {
                    engine::ClassicLocaleScope locale;
                    std::string text;
                    engine::format_text(text, "result.a = add(tex0.a, %g);\n", static_cast<double>(0.5f - threshold));
                    program->shader_core.append(text);
                }
            }
        } else {
            if (!without_sprites) {
                set_deform_stage(program.get(), engine::DeformVerticesType::tree_it_tree, far_distance);
            }
            if (!settings.collision_detection) {
                program->options |= engine::ShaderProgramOption::non_solid;
            }
            program->transparency_mode = engine::TransparencyMode::opaque;
            auto const stem_index = static_cast<std::uint32_t>(settings.stem_color_set - 1);
            program->shader_core.append(stem_index <= 3 ? STEM_TEXTS[stem_index] : "result = tex0;\n");
        }
        if (!constant_lighting) {
            if (roughness_unit != -1) {
                std::string text;
                engine::format_text(text, "roughness = tex%d.x;\n", roughness_unit);
                program->shader_core.append(text);
            } else {
                program->shader_core.append("roughness = 1;\n");
            }
            program->shader_core.append("metallic = 0;\n");
            if (!without_sprites) {
                program->extended_options |= sprite_extended_options;
            }
        }
        program->shader_core.append("ambient = add(color.a, 0.2);\n");
        program->set_alpha_from_vertex();
        program->save(*job, material_path);
        data.files.try_emplace(material_object->name, material_path);
        ++material_index;
    }
    data.flags |= scene_object_flags::PRIVATE_OBJECT;
    data.save(*job, nl2sco_path);
    result.assign(nl2sco_path);
    return result;
}

namespace {
constexpr std::int32_t sprite_load_mode = 4;

constexpr std::int32_t SPRITE_ROTATION_COUNT = 8;

constexpr std::uint16_t g_buffer_flags = 0x18;

constexpr std::uint32_t sprite_texture_flag = 0x20;

constexpr std::uint32_t sprite_extended_options_flags = 0x100;

constexpr std::array<std::int32_t, 6> SPRITE_TILE_WIDTHS = {64, 64, 128, 128, 256, 256};

constexpr std::array<std::int32_t, 6> SPRITE_TILE_HEIGHTS = {64, 128, 128, 256, 256, 512};

constexpr std::int32_t DEFAULT_SPRITE_TILE_SIZE = 0x80;

constexpr std::array<float, 6> SPRITE_ANGLES = {engine::radians(45.0f), engine::radians(90.0f), engine::radians(135.0f), engine::radians(180.0f), 3.926991f, engine::radians(270.0f)};

constexpr std::array<float, 6> SPRITE_TOP_VIEW_ANGLES = {0.89759797f, 1.7951959f, 2.6927938f, 3.5903919f, 4.48799f, 5.3855877f};

struct SpriteScene {
    TreeTool* conversion;
    engine::JobState* job;
    NLSceneObject* scene_object;
    engine::FilePath* base_path;
    std::string* mesh_name;
    std::string* sprite_name;
    engine::FilePath* model_path;
    engine::FilePath* material_path;
    engine::FilePath* sprite_path;
    engine::FilePath* normal_sprite_path;
};

void write_sprite_material(SpriteScene const& scene, bool top_view) {
    auto program = engine::make_shader_program();
    std::int32_t unit = 0;
    auto* const sprite_unit = program->add_tex_unit(&unit);
    sprite_unit->set_map_sprite_lod(*scene.sprite_path);
    sprite_unit->set_tc_gen_base();
    sprite_unit->texture_flags |= sprite_texture_flag;
    sprite_unit->wrap_mode = engine::WrapMode::clamp;
    if (scene.conversion->settings.generate_sprite_normal_map) {
        std::int32_t normal_unit = 0;
        auto* const normal_texture_unit = program->add_tex_unit(&normal_unit);
        normal_texture_unit->set_map_sprite_lod(*scene.normal_sprite_path);
        normal_texture_unit->set_tc_gen_base();
        normal_texture_unit->set_bump_normal_gloss();
        normal_texture_unit->wrap_mode = engine::WrapMode::clamp;
        program->set_color_from_bump_lighting();
    } else {
        program->set_color_from_constant_lighting();
    }
    program->shader_core.assign("metallic = 0; roughness = 1; result = tex0;\n");
    program->options |= engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::linear_shading;
    program->extended_options |= sprite_extended_options_flags;
    program->set_cutout(0.5f);
    program->set_deform_vertices_stage_count(1);
    program->deform_vertices_stages[0].type = top_view ? engine::DeformVerticesType::autosprite : engine::DeformVerticesType::autosprite2;
    program->save(*scene.job, *scene.material_path);
}

void write_sprite_model(SpriteScene const& scene, bool top_view, engine::Vector3<float> const& center, float radius, float vertical_radius) {
    engine::IntrusivePointer<engine::Model> model(new engine::Model());
    auto* const mesh = new engine::StandardMesh();
    engine::IntrusivePointer<engine::StandardMesh> mesh_owner(mesh);
    mesh->set_name(*scene.mesh_name);
    auto material = engine::Material::create();
    material->reset();
    material->set_name(*scene.sprite_name);
    material->set_texture(*scene.sprite_path);
    add_tree_it_sprite_quad(mesh, SpriteFacing::positive_z, top_view ? 1 : 0, material.get(), center.x - radius, radius + center.x,
                            center.y - vertical_radius, vertical_radius + center.y, center.z, scene.conversion->settings.scale,
                            0.125f);
    model->add_mesh(mesh);
    model->create_mesh_node(mesh);
    model->update_material_list();
    engine::FilePath directory = *scene.model_path;
    directory.reduce_to_directory();
    bool placeholder_texture_used = false;
    auto exported = engine::export_lightwave_model(model.get(), directory, *scene.model_path, engine::LightWaveExportFlag{}, &placeholder_texture_used);
    if (exported.object == nullptr) {
        return;
    }
    auto file = engine::open_normal_file(*scene.model_path);
    if (file == nullptr) {
        return;
    }
    bool verbose = false;
    engine::write_lightwave_object(&verbose, *scene.job, exported.object.get(), file.get());
}

bool render_sprite_views(SpriteScene const& scene, bool top_view, SceneObjectInstance* instance, engine::RendererContext* context,
                         engine::Vector3<float> const& center, float radius, float vertical_radius) {
    auto const index = static_cast<std::uint32_t>(scene.conversion->settings.sprite_resolution);
    auto const tile_width = index <= 5 ? SPRITE_TILE_WIDTHS[index] : DEFAULT_SPRITE_TILE_SIZE;
    auto const tile_height = index <= 5 ? SPRITE_TILE_HEIGHTS[index] : DEFAULT_SPRITE_TILE_SIZE;
    auto const atlas_width = tile_width << 3;
    auto sprite_bitmap = engine::create_bitmap();
    auto normal_bitmap = engine::create_bitmap();
    sprite_bitmap->set_size({.width = atlas_width, .height = tile_height});
    normal_bitmap->set_size({.width = atlas_width, .height = tile_height});
    std::uint16_t const buffer_flags = g_buffer_flags;
    auto const super_sampling = scene.conversion->settings.super_sampling;
    engine::gui::Size const buffer_size = {.width = tile_width * super_sampling, .height = tile_height * super_sampling};
    auto g_buffer = engine::create_g_buffer(*scene.job, buffer_size, buffer_size, 0, &buffer_flags);
    if (g_buffer != nullptr) {
        engine::reset_wind_animation();
        engine::gui::Size const tile_size = {.width = tile_width, .height = tile_height};
        auto render_view = [&](std::int32_t top_view_argument, std::int32_t tile_index, float angle) {
            return render_tree_it_sprite_tile(scene.conversion, scene.job, context, g_buffer.get(), top_view_argument, &center, instance,
                                              sprite_bitmap.get(), normal_bitmap.get(), tile_size,
                                              {.x = tile_width * tile_index, .y = 0}, angle, radius, vertical_radius);
        };
        if (!render_view(0, 0, 0.0f)) {
            return false;
        }
        for (std::int32_t view = 1; view != 7; ++view) {
            auto const angle = top_view ? SPRITE_TOP_VIEW_ANGLES[static_cast<std::size_t>(view - 1)]
                                             : SPRITE_ANGLES[static_cast<std::size_t>(view - 1)];
            if (!render_view(0, view, angle)) {
                return false;
            }
        }
        auto const last_angle = top_view ? 0.0f : 5.4977875f;
        if (!render_view(top_view ? 1 : 0, 7, last_angle)) {
            return false;
        }
        {
            auto saver = engine::create_png_bitmap_loader_and_saver(false);
            scene.sprite_path->assign(*scene.base_path);
            scene.sprite_path->append("_sprite.png");
            saver->save_to_file(sprite_bitmap.get(), *scene.sprite_path, false, true, UINT8_MAX);
            scene.normal_sprite_path->assign(*scene.base_path);
            scene.normal_sprite_path->append("_sprite_n.png");
            if (scene.conversion->settings.generate_sprite_normal_map) {
                saver->save_to_file(normal_bitmap.get(), *scene.normal_sprite_path, false, false, UINT8_MAX);
            }
        }
        g_buffer.reset();
    }
    scene.model_path->assign(*scene.base_path);
    scene.model_path->append("_sprite.lwo");
    scene.material_path->assign(*scene.base_path);
    scene.material_path->append("_sprite.nl2mat");
    write_sprite_material(scene, top_view);
    write_sprite_model(scene, top_view, center, radius, vertical_radius);
    return true;
}

bool generate_sprite_files(SpriteScene const& scene) {
    SceneObjectInstanceArguments arguments;
    auto instance = scene.scene_object->create_instance(scene.job, &arguments);
    if (instance == nullptr) {
        return true;
    }
    engine::RendererContextAcquisition acquisition(engine::Renderer::instance());
    instance->update_transform(scene.job);
    update_pending_scene_object_instances(false, true);
    engine::AxisAlignedBoundingBox discarded;
    instance->bounds(&discarded);
    auto const bounds = compute_tree_it_instance_bounds(instance.get(), SPRITE_ROTATION_COUNT);
    auto const top_view = scene.conversion->settings.with_top_view;
    auto radius = bounds.half_extents.x < bounds.half_extents.z ? bounds.half_extents.z : bounds.half_extents.x;
    float vertical_radius;
    if (top_view) {
        if (radius < bounds.half_extents.y) {
            radius = bounds.half_extents.y;
        }
        vertical_radius = radius;
    } else {
        vertical_radius = radius * 1.01f;
        if (!(bounds.half_extents.y < vertical_radius)) {
            vertical_radius = bounds.half_extents.y;
        }
    }
    return render_sprite_views(scene, top_view, instance.get(), acquisition.lock.context, bounds.center, radius, vertical_radius);
}
}

TreeItSpriteFiles TreeTool::generate_sprites(engine::JobState* job, engine::FilePath* nl2sco_path, engine::FilePath* base_path,
                                                     std::string* mesh_name, std::string* sprite_name) {
    engine::FilePath model_path;
    engine::FilePath material_path;
    engine::FilePath sprite_path;
    engine::FilePath normal_sprite_path;
    std::uint8_t const load_request_flag = 0;
    auto scene_object = NLSceneObject::create(*nl2sco_path, nullptr, sprite_load_mode, nullptr, &load_request_flag);
    if (scene_object.get()->initialize(job)) {
        SpriteScene const scene = {
            .conversion = this,
            .job = job,
            .scene_object = scene_object.get(),
            .base_path = base_path,
            .mesh_name = mesh_name,
            .sprite_name = sprite_name,
            .model_path = &model_path,
            .material_path = &material_path,
            .sprite_path = &sprite_path,
            .normal_sprite_path = &normal_sprite_path,
        };
        if (!generate_sprite_files(scene)) {
            return {};
        }
    }
    return TreeItSpriteFiles{std::move(model_path), std::move(material_path)};
}
}
