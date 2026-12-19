#include "engine/object_material_library.hpp"

#include "engine/fast_atof.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/locale_scope.hpp"
#include "engine/model_loader.hpp"
#include "engine/object_material.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/string_tools.hpp"
#include "engine/wavefront_text.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
ObjectMaterial* ObjectMaterialLibrary::add_material(char const* name) {
    std::unique_ptr<ObjectMaterial> material(new ObjectMaterial);
    material->name.assign(name);
    auto* const created = material.get();
    materials.push_back(std::move(material));
    return created;
}

void ObjectMaterialLibrary::skip_tokens(std::string& line, std::string& token, int count) {
    for (auto index = 0; index < count; ++index) {
        next_wavefront_token(line, token, true);
    }
}

bool ObjectMaterialLibrary::consume_bump_option(std::string& line, std::string& token, ObjectMaterial* material) {
    if (token == "-bm") {
        auto const found = next_wavefront_token(line, token, true);
        auto value = 1.0f;
        if (found) {
            value = static_cast<float>(fast_atof(token.c_str()));
        }
        if (material != nullptr) {
            material->bump_scale = value;
        }
        return true;
    }
    if (token == "-clamp" || token == "-blendu" || token == "-blendv" || token == "-imfchan") {
        skip_tokens(line, token, 1);
        return true;
    }
    if (token == "-mm") {
        skip_tokens(line, token, 2);
        return true;
    }
    if (string_equals(token, "-o") || string_equals(token, "-s") || string_equals(token, "-t")) {
        skip_tokens(line, token, 3);
        return true;
    }
    if (string_equals(token, "-texres")) {
        skip_tokens(line, token, 1);
        return true;
    }
    return false;
}

bool ObjectMaterialLibrary::read_three_floats(std::string& line, std::string& token, std::array<float, 3>& values) {
    return next_wavefront_float(line, token, values[0]) && next_wavefront_float(line, token, values[1]) &&
           next_wavefront_float(line, token, values[2]);
}

std::unique_ptr<ObjectMaterialLibrary> ObjectMaterialLibrary::parse(ModelLoader* loader, JobState* job, File* file) {
    std::unique_ptr<ObjectMaterialLibrary> result;
    if (file == nullptr) {
        return result;
    }
    ClassicLocaleScope locale;
    FilePath name_path(file->path());
    FilePath directory(name_path);
    directory.reduce_to_directory();
    loader->file_path.assign(name_path);
    if (!file->open_for_reading()) {
        loader->report_error(*job, "Cannot open file");
        return result;
    }
    result.reset(new ObjectMaterialLibrary);
    ObjectMaterial* material = nullptr;
    auto ok = true;
    std::string line;
    std::string token;
    std::string continuation;
    auto const report = [&](char const* text) {
        loader->report_error(*job, text);
        ok = false;
    };
    while (!file->end_of_file()) {
        file->read_line(line);
        if (line.empty() || static_cast<std::uint8_t>(line.front()) == '#') {
            continue;
        }
        trim(line);
        while (*(line.data() + (static_cast<std::ptrdiff_t>(line.size()) - 1)) == '\\' && !file->end_of_file()) {
            line.pop_back();
            file->read_line(continuation);
            trim(continuation);
            trim(line);
            line.push_back(' ');
            line.append(continuation);
        }
        if (!next_wavefront_token(line, token, true)) {
            report("Cannot decode line");
            continue;
        }
        if (token == "newmtl") {
            trim(line);
            if (line.empty()) {
                report("Cannot parse newmtl");
                continue;
            }
            if (!ok) {
                continue;
            }
            material = result->add_material(line.c_str());
            log_model_loader_message(loader, "Detected newmtl: '%s'", line.c_str());
        } else if (token == "map_Ks") {
            trim(line);
            if (line.empty()) {
                continue;
            }
            while (next_wavefront_token(line, token, false)) {
                if (token == "-blendu" || token == "-blendv" || token == "-cc" || token == "-clamp") {
                    skip_tokens(line, token, 1);
                    continue;
                }
                if (token == "-mm") {
                    skip_tokens(line, token, 2);
                    continue;
                }
                if (token == "-o" || token == "-s" || token == "-t") {
                    skip_tokens(line, token, 3);
                    continue;
                }
                if (string_equals(token, "-texres")) {
                    skip_tokens(line, token, 1);
                    continue;
                }
                if (material != nullptr && material->texture_names[1].empty()) {
                    material->texture_names[1] = token;
                    material->texture_names[1].append(line.data(), line.size());
                    log_model_loader_message(loader, "Detected map_Ks: '%s'", material->texture_names[1].c_str());
                }
                line.clear();
            }
        } else if (token == "map_Kd") {
            trim(line);
            if (line.empty()) {
                continue;
            }
            while (next_wavefront_token(line, token, false)) {
                if (token == "-blendu" || token == "-blendv" || token == "-cc" || token == "-clamp") {
                    skip_tokens(line, token, 1);
                    continue;
                }
                if (token == "-mm") {
                    skip_tokens(line, token, 2);
                    continue;
                }
                if (token == "-o" || token == "-s" || string_equals(token, "-t")) {
                    skip_tokens(line, token, 3);
                    continue;
                }
                if (string_equals(token, "-texres")) {
                    skip_tokens(line, token, 1);
                    continue;
                }
                if (material != nullptr && material->texture_names[0].empty()) {
                    material->texture_names[0] = token;
                    material->texture_names[0].append(line.data(), line.size());
                    log_model_loader_message(loader, "Detected map_Kd: '%s'", material->texture_names[0].c_str());
                }
                line.clear();
            }
        } else if (token == "bump") {
            trim(line);
            if (line.empty()) {
                continue;
            }
            while (next_wavefront_token(line, token, false)) {
                if (consume_bump_option(line, token, material)) {
                    continue;
                }
                if (material != nullptr && material->texture_names[2].empty()) {
                    material->texture_names[2] = token;
                    material->texture_names[2].append(line.data(), line.size());
                    log_model_loader_message(loader, "Detected bump: '%s'", material->texture_names[2].c_str());
                }
                line.clear();
            }
        } else if (token == "Kd") {
            std::array<float, 3> values;
            if (!read_three_floats(line, token, values)) {
                report("Cannot parse Kd");
                continue;
            }
            if (!ok || material == nullptr) {
                continue;
            }
            material->diffuse = values;
            material->has_diffuse = true;
            log_model_loader_message(loader, "Detected Kd: '%f %f %f'", values[0], values[1], values[2]);
        } else if (token == "Ka") {
            std::array<float, 3> values;
            if (!read_three_floats(line, token, values)) {
                report("Cannot parse Ka");
                continue;
            }
            if (!ok || material == nullptr) {
                continue;
            }
            material->ambient = values;
            material->has_ambient = true;
            log_model_loader_message(loader, "Detected Ka: '%f %f %f'", values[0], values[1], values[2]);
        } else if (string_equals(token, "Ks")) {
            std::array<float, 3> values = {};
            if (!read_three_floats(line, token, values)) {
                report("Cannot parse Ks");
                continue;
            }
            if (!ok || material == nullptr) {
                continue;
            }
            material->specular = values;
            material->has_specular = true;
            log_model_loader_message(loader, "Detected Ks: '%f %f %f'", values[0], values[1], values[2]);
        } else if (string_equals(token, "Ns")) {
            auto value = 0.0f;
            auto const found = next_wavefront_float(line, token, value);
            if (found && material != nullptr) {
                material->shininess = value;
                material->has_shininess = true;
            }
        } else if (string_equals(token, "Tr")) {
            auto value = 0.0f;
            auto const found = next_wavefront_float(line, token, value);
            if (found && material != nullptr) {
                material->transparency = value;
                material->has_transparency = true;
            }
        } else if (string_equals(token, "d")) {
            auto value = 1.0f;
            auto const found = next_wavefront_float(line, token, value);
            if (found && material != nullptr) {
                material->dissolve = value;
                material->has_dissolve = true;
            }
        } else if (string_equals(token, "illum")) {
            auto const found = next_wavefront_token(line, token, true);
            if (found && material != nullptr) {
                material->illumination_model = std::atoi(token.c_str());
                material->has_illumination_model = true;
            }
        } else if (string_equals(token, "Tf")) {
            std::array<float, 3> values = {};
            if (next_wavefront_token(line, token, true)) {
                if (string_equals(token, "xyz") || string_equals(token, "spectral")) {
                    continue;
                }
                std::string combined(token);
                combined.push_back(' ');
                combined.append(line.data(), line.size());
                line.swap(combined);
            }
            if (!read_three_floats(line, token, values)) {
                report("Cannot parse Tf");
                continue;
            }
            if (!ok || material == nullptr) {
                continue;
            }
            material->transmission_filter = values;
            material->has_transmission_filter = true;
            log_model_loader_message(loader, "Detected Tf: '%f %f %f'", values[0], values[1], values[2]);
        } else {
            log_model_loader_message(loader, "Unknown token '%s'", token.c_str());
        }
    }
    file->close();
    if (!ok) {
        result.reset();
    }
    return result;
}
}
