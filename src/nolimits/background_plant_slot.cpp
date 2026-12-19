#include "nolimits/background_plant_slot.hpp"

#include "engine/file.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/xml.hpp"
#include "engine/xml_element.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/park_read_chunks.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace nolimits {
namespace {
char const* incomplete_plant_message(bool texture_found, bool width_found) {
    if (!texture_found) {
        return "No <texture> tag found";
    }
    if (!width_found) {
        return "No width param found";
    }
    return "No height param found";
}
}

void BackgroundPlantSlot::reset() {
    preview.clear();
    description.clear();
    height = 0.0f;
    width = 0.0f;
    texture.clear();
    allow_triangles = false;
    allow_mirror = false;
    trunk_sink = 0.0f;
}

bool BackgroundPlantSlot::load(engine::JobState& job, engine::FilePath const& path) {
    engine::FilePath directory;
    std::string text;
    engine::XMLTagIterator tags;
    engine::XMLTagIterator parameters;
    reset();
    auto const fail = [&](char const* message) {
        job.add_path_error_formatted(path, message);
        job.add_file_failure(path, false);
        reset();
        return false;
    };
    auto const file = job.open_file(path, false);
    if (file == nullptr) {
        reset();
        return false;
    }
    path.get_directory(directory);
    engine::XMLDocumentScope scope;
    auto error = scope.document.load(file.get());
    if (error != nullptr) {
        job.add_load_error(error);
        error.reset();
        reset();
        return false;
    }
    auto* const root = scope.document.root.get();
    if (root == nullptr || root->name != "root") {
        reset();
        return false;
    }
    tags = root->tag_elements("backgroundplant");
    auto* const plant = tags.next();
    if (plant == nullptr) {
        return fail("No <backgroundplant> tag found");
    }
    auto texture_found = false;
    auto height_found = false;
    auto width_found = false;
    auto* const description_tag = plant->find_tag_element("description");
    if (description_tag != nullptr) {
        auto const* const description_text = description_tag->text();
        if (description_text != nullptr) {
            description = *description_text;
        }
    }
    auto* const preview_tag = plant->find_tag_element("preview");
    if (preview_tag != nullptr && preview_tag->get_text(text)) {
        engine::FilePath source(text);
        directory.resolve_relative(source, preview);
    }
    auto* const texture_tag = plant->find_tag_element("texture");
    if (texture_tag != nullptr && texture_tag->get_text(text)) {
        engine::FilePath source(text);
        directory.resolve_relative(source, texture);
        texture_found = true;
    }
    parameters = {.position = plant->children.data(), .end = plant->children.data() + plant->children.size(), .name = nullptr};
    for (auto* parameter = parameters.next(); parameter != nullptr; parameter = parameters.next()) {
        if (parameter->name != "param") {
            continue;
        }
        parameter->get_bool_attribute("allowtriangles", allow_triangles);
        parameter->get_bool_attribute("allowmirror", allow_mirror);
        double value;
        auto sink = trunk_sink;
        if (parameter->get_double_attribute("trunksink", value)) {
            sink = static_cast<float>(value);
        }
        trunk_sink = sink > 0.0f ? std::fmin(sink, 1.0f) : 0.0f;
        if (parameter->get_double_attribute("width", value)) {
            width = static_cast<float>(value);
            width_found = true;
        }
        if (parameter->get_double_attribute("height", value)) {
            height = static_cast<float>(value);
            height_found = true;
        }
    }
    while (tags.next() != nullptr) {
        std::string path_text;
        path.get_text(path_text);
        engine::log_warning("%s: Ignoring additional <backgroundplant> tag\n", path_text.c_str());
    }
    if (!texture_found || !width_found || !height_found) {
        return fail(incomplete_plant_message(texture_found, width_found));
    }
    return true;
}
}
