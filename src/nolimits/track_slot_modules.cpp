#include "nolimits/track_slot_modules.hpp"

#include "engine/file.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/lowlevelshader/contains_name.hpp"
#include "engine/scalar_math.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_module_lists.hpp"
#include "nolimits/slot_decal.hpp"

#include <string>
#include <utility>

namespace nolimits {

namespace {

void read_vector(engine::XMLTagElement const* tag, char const* name, engine::Vector3<float>& target) {
    engine::Vector3<float> value;
    if (tag->get_tag_vector3(name, value)) {
        target = value;
    }
}

bool module_is_excluded(engine::XMLTagElement const* module_tag, engine::FilePath const& path, OptionNames const* options, std::string& text) {
    auto conditions = module_tag->tag_elements("condition");
    while (auto const* const condition = conditions.next()) {
        if (condition->get_attribute("if_option", text)) {
            auto const* const name = text.c_str();
            if (!engine::lowlevelshader::contains_name(&options->names, &name)) {
                return true;
            }
            continue;
        }
        if (condition->get_attribute("if_not_option", text)) {
            auto const* const name = text.c_str();
            if (engine::lowlevelshader::contains_name(&options->names, &name)) {
                return true;
            }
            continue;
        }
        std::string path_text;
        path.get_text(path_text);
        engine::log_error("%s: Invalid condition: either if_option or if_not_option attribute must be specified\n", path_text.c_str());
    }
    return false;
}

void read_replacements(engine::XMLTagElement const* module_tag, ModuleEntry& entry) {
    auto nodes = module_tag->tag_elements("nodename");
    while (auto const* const node = nodes.next()) {
        ModuleReplacement replacement;
        if (!node->get_attribute("old", replacement.old_name)) {
            continue;
        }
        if (!node->get_attribute("new", replacement.new_name)) {
            continue;
        }
        entry.replacements.push_back(std::move(replacement));
    }
}

}

void ModuleEntry::read_cameras(engine::XMLTagElement const* module_tag) {
    auto camera_tags = module_tag->tag_elements("camera");
    while (auto const* const camera = camera_tags.next()) {
        ModuleCamera module_camera;
        if (!camera->get_attribute("name", module_camera.name)) {
            continue;
        }
        engine::Vector3<float> translation;
        engine::Vector3<float> rotation;
        read_vector(camera, "translation", translation);
        read_vector(camera, "rotation", rotation);
        engine::Vector3<float> const scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
        compose_transform(&module_camera.transform, &translation, &rotation, &scale);
        cameras.push_back(module_camera);
    }
}

void SlotModuleLists::read_beams(engine::JobState& job_state, engine::XMLTagElement const* object_modules, engine::FilePath const& path,
                                 OptionNames const* options, std::string& text) {
    auto beam_tags = object_modules->tag_elements("beam");
    while (auto const* const beam_tag = beam_tags.next()) {
        if (module_is_excluded(beam_tag, path, options, text)) {
            continue;
        }
        ModuleBeam beam;
        auto width = 0.0;
        auto height = 0.0;
        auto const complete = beam_tag->get_tag_vector3("pos1", beam.from) && beam_tag->get_tag_vector3("pos2", beam.to) &&
                              beam_tag->get_double_attribute("width", width) && beam_tag->get_double_attribute("height", height) &&
                              beam_tag->get_attribute("mat", text);
        if (complete) {
            beam.width = static_cast<float>(width);
            beam.height = static_cast<float>(height);
            beam.has_start_bevel = beam_tag->get_tag_vector3("bevel1", beam.start_bevel);
            beam.has_end_bevel = beam_tag->get_tag_vector3("bevel2", beam.end_bevel);
            beam.rounded = beam_tag->has_tag_element("rounded_high");
            if (text == "AUTOTIE") {
                beam.material = BeamMaterial::tie;
                beams.push_back(beam);
                continue;
            }
            if (text == "AUTOMAIN") {
                beam.material = BeamMaterial::main;
                beams.push_back(beam);
                continue;
            }
            job_state.add_path_error_formatted(path, "unknown beam material: %s", text.c_str());
        }
        job_state.add_path_error_formatted(path, "incomplete beam");
    }
}

namespace {

void read_wheel_rotation(engine::XMLTagElement const* module_tag, ModuleEntry& entry) {
    auto const* const wheel = module_tag->find_tag_element("wheelrotation");
    if (wheel == nullptr) {
        return;
    }
    auto flip = false;
    if (wheel->get_bool_attribute("flip", flip)) {
        entry.wheel_flip = flip;
    }
    auto scale = 0.0;
    if (wheel->get_double_attribute("scale", scale)) {
        entry.wheel_scale = static_cast<float>(scale);
    }
}

}

void compose_transform(engine::Matrix4x3rm<float>* transform, engine::Vector3<float> const* translation, engine::Vector3<float> const* rotation,
                       engine::Vector3<float> const* scale) {
    transform->rows = {{{1.0f, 0.0f, 0.0f, translation->x}, {0.0f, 1.0f, 0.0f, translation->y}, {0.0f, 0.0f, 1.0f, translation->z}}};
    if (rotation->y != 0) {
        transform->rotate_locally_around_y(engine::radians(rotation->y));
    }
    if (rotation->x != 0) {
        transform->rotate_locally_around_x(engine::radians(rotation->x));
    }
    if (rotation->z != 0) {
        transform->rotate_locally_around_z(engine::radians(rotation->z));
    }
    if (!(scale->x != 1.0f || scale->y != 1.0f || scale->z != 1.0f)) {
        return;
    }
    for (auto& row : transform->rows) {
        row[0] = scale->x * row[0];
        row[1] = scale->y * row[1];
        row[2] = scale->z * row[2];
    }
}

void SlotModuleLists::load(engine::JobState& job_state, engine::FilePath const& data_folder, engine::FilePath const& path, OptionNames const* options) {
    modules.clear();
    decals.clear();
    bolts.clear();
    beams.clear();
    engine::FilePath full_path;
    engine::FilePath directory;
    std::string text;
    if (path.is_absolute_or_protocol()) {
        full_path.assign(path);
    } else {
        full_path.assign(data_folder);
        full_path.append_path(path);
    }
    auto const file = job_state.open_file(full_path, false);
    if (file == nullptr) {
        return;
    }
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    auto const error = document.load(file.get());
    if (error != nullptr) {
        job_state.add_load_error(error);
        return;
    }
    auto moved_directory = full_path.directory();
    directory.assign_moved(moved_directory);
    if (document.root == nullptr || document.root->name != "root") {
        return;
    }
    auto const* const object_modules = document.root->find_tag_element("object_modules");
    if (object_modules == nullptr) {
        return;
    }
    read_bolts(object_modules, "bolt", false);
    read_bolts(object_modules, "nut", true);
    read_beams(job_state, object_modules, path, options, text);
    SlotDecal::read_all(object_modules, directory, decals);
    auto module_tags = object_modules->tag_elements("module");
    while (auto const* const module_tag = module_tags.next()) {
        if (module_is_excluded(module_tag, path, options, text)) {
            continue;
        }
        ModuleEntry entry;
        SlotDecal::read_all(module_tag, directory, entry.decals);
        if (module_tag->get_tag_text("path", text)) {
            engine::FilePath relative;
            relative.text = text;
            directory.resolve_relative(relative, entry.path);
        }
        entry.static_object = module_tag->has_tag_element("static_object");
        engine::Vector3<float> translation;
        engine::Vector3<float> base_translation;
        engine::Vector3<float> rotation;
        engine::Vector3<float> base_rotation;
        engine::Vector3<float> scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
        engine::Vector3<float> base_scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
        read_replacements(module_tag, entry);
        entry.read_cameras(module_tag);
        read_wheel_rotation(module_tag, entry);
        entry.read_replacement_color(module_tag);
        read_vector(module_tag, "translation", translation);
        read_vector(module_tag, "basetranslation", base_translation);
        read_vector(module_tag, "rotation", rotation);
        read_vector(module_tag, "baserotation", base_rotation);
        read_vector(module_tag, "scale", scale);
        read_vector(module_tag, "basescale", base_scale);
        engine::Matrix4x3rm<float> base_transform;
        compose_transform(&base_transform, &base_translation, &base_rotation, &base_scale);
        engine::Matrix4x3rm<float> local_transform;
        compose_transform(&local_transform, &translation, &rotation, &scale);
        entry.transform = local_transform * base_transform;
        modules.push_back(entry);
    }
}

}
