#include "engine/buffered_text_reader.hpp"
#include "engine/fast_atof.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/model_loader.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/string_tools.hpp"
#include "engine/wavefront_text.hpp"
#include "engine/object_corner.hpp"
#include "engine/object_face.hpp"
#include "engine/object_group.hpp"
#include "engine/object_material_library.hpp"
#include "engine/wavefront_classes.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

namespace engine {

namespace {

constexpr std::size_t MAXIMUM_VERTEX_COUNT = 0x7ffffffd;

enum class CornerError {
    none,
    vertex_index,
    texture_index,
    normal_index,
    face_syntax,
};

bool scan_integer(char const*& cursor, char const* end, std::int32_t& value) {
    std::int32_t accumulated = 0;
    auto negative = false;
    auto at_start = true;
    while (cursor < end) {
        auto const character = *cursor;
        if (static_cast<std::uint32_t>(character - '0') < 10) {
            at_start = false;
            accumulated = static_cast<std::int32_t>(static_cast<std::uint32_t>(accumulated) * 10 + static_cast<std::uint32_t>(character) - '0');
            ++cursor;
            continue;
        }
        if (character == '+') {
            if (!at_start) {
                return false;
            }
            at_start = true;
            ++cursor;
            continue;
        }
        if (character == '-') {
            if (!at_start) {
                return false;
            }
            ++cursor;
            negative = true;
            at_start = true;
            continue;
        }
        if (character != '/') {
            return false;
        }
        break;
    }
    value = negative ? static_cast<std::int32_t>(0 - static_cast<std::uint32_t>(accumulated)) : accumulated;
    return true;
}

std::int32_t resolved_index(std::int32_t value, std::uint32_t count) {
    if (value >= 0) {
        return value;
    }
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(value) + count + 1);
}

CornerError parse_corner(std::string const& token, std::uint32_t position_count, std::uint32_t texture_count, std::uint32_t normal_count,
                         ObjectCorner& corner) {
    corner = {.position = 0, .normal = 0, .texture = 0};
    auto const* cursor = token.c_str();
    auto const* const end = cursor + token.size();
    if (token.size() < 1) {
        return CornerError::vertex_index;
    }
    std::int32_t value = 0;
    if (!scan_integer(cursor, end, value)) {
        return CornerError::vertex_index;
    }
    value = resolved_index(value, position_count);
    corner.position = value;
    if (static_cast<std::uint32_t>(value) - 1 >= position_count) {
        return CornerError::vertex_index;
    }
    if (cursor == end) {
        return CornerError::none;
    }
    if (*cursor != '/') {
        return CornerError::face_syntax;
    }
    ++cursor;
    if (cursor == end) {
        return CornerError::face_syntax;
    }
    if (*cursor != '/') {
        if (cursor >= end) {
            return CornerError::texture_index;
        }
        if (!scan_integer(cursor, end, value)) {
            return CornerError::texture_index;
        }
        value = resolved_index(value, texture_count);
        corner.texture = value;
        if (static_cast<std::uint32_t>(value) > texture_count) {
            return CornerError::texture_index;
        }
        if (cursor == end) {
            return CornerError::none;
        }
        if (*cursor != '/') {
            return CornerError::face_syntax;
        }
    }
    ++cursor;
    if (cursor >= end) {
        return CornerError::face_syntax;
    }
    if (!scan_integer(cursor, end, value)) {
        return CornerError::face_syntax;
    }
    value = resolved_index(value, normal_count);
    corner.normal = value;
    if (static_cast<std::uint32_t>(value) > normal_count) {
        return CornerError::normal_index;
    }
    return cursor == end ? CornerError::none : CornerError::face_syntax;
}

}

ObjectFileDataReference parse_object_file(ObjectFileLoader* loader, JobState* job, File* file) {
    ObjectFileDataReference result;
    if (file == nullptr) {
        return result;
    }
    BufferedTextReader reader(file);
    FilePath name_path(reader.file->path());
    FilePath directory(name_path);
    directory.reduce_to_directory();
    std::string file_name;
    name_path.get_text(file_name);
    if (!reader.open()) {
        job->add_error_formatted("%s: Cannot open file", file_name.c_str());
        job->add_file_failure(name_path, false);
        return result;
    }
    result.reset(new ObjectFileData);
    auto* const data = result.get();
    auto ok = true;
    ObjectGroup* current_group = nullptr;
    std::int32_t material_index = -1;
    std::int32_t smoothing_group = 0;
    std::string line;
    std::string token;
    std::string continuation;
    std::int32_t line_number = 0;
    auto const report = [&](char const* format) {
        job->add_error_formatted(format, file_name.c_str());
        job->add_file_failure(name_path, false);
        ok = false;
    };
    auto const report_at_line = [&](char const* format) {
        job->add_error_formatted(format, file_name.c_str(), line_number);
        job->add_file_failure(name_path, false);
        ok = false;
    };
    auto const ensure_group = [&] {
        if (current_group == nullptr) {
            current_group = data->add_group(std::string(), false);
        }
    };
    while (reader.consumed != reader.file_size) {
        reader.read_line(line);
        ++line_number;
        if (line.empty() || static_cast<std::uint8_t>(line.front()) == '#') {
            continue;
        }
        trim(line);
        while (!line.empty() && line.back() == '\\' && reader.consumed != reader.file_size) {
            line.pop_back();
            reader.read_line(continuation);
            ++line_number;
            trim(continuation);
            trim(line);
            line.push_back(' ');
            line.append(continuation);
        }
        if (!next_wavefront_token(line, token, true)) {
            report("%s: Cannot decode line");
            continue;
        }
        if (token == "v") {
            float x = 0;
            float y = 0;
            float z = 0;
            auto complete = next_wavefront_token(line, token, true);
            if (complete) {
                x = static_cast<float>(fast_atof(token.c_str()));
                complete = next_wavefront_token(line, token, true);
            }
            if (complete) {
                y = static_cast<float>(fast_atof(token.c_str()));
                complete = next_wavefront_token(line, token, true);
            }
            if (complete) {
                z = static_cast<float>(fast_atof(token.c_str()));
            } else {
                report("%s: Cannot parse vertex");
            }
            std::array<float, 4> color = {};
            if (next_wavefront_token(line, token, true)) {
                auto const red = static_cast<float>(fast_atof(token.c_str()));
                if (next_wavefront_token(line, token, true)) {
                    auto const green = static_cast<float>(fast_atof(token.c_str()));
                    if (next_wavefront_token(line, token, true)) {
                        auto const blue = static_cast<float>(fast_atof(token.c_str()));
                        float alpha = 0;
                        if (next_wavefront_float(line, token, alpha)) {
                            color = {red, green, blue, alpha};
                        }
                    }
                }
            }
            if (ok) {
                ensure_group();
                auto const count = data->positions.size();
                if (static_cast<std::int32_t>(count) > static_cast<std::int32_t>(MAXIMUM_VERTEX_COUNT)) {
                    report("%s: too many vertices");
                } else if (count <= MAXIMUM_VERTEX_COUNT) {
                    data->positions.push_back({.x = x, .y = y, .z = z, .color = color});
                }
            }
        } else if (token == "vn") {
            ObjectVector normal = {.x = 0, .y = 0, .z = 0};
            auto complete = next_wavefront_token(line, token, true);
            if (complete) {
                normal.x = static_cast<float>(fast_atof(token.c_str()));
                complete = next_wavefront_token(line, token, true);
            }
            if (complete) {
                normal.y = static_cast<float>(fast_atof(token.c_str()));
                complete = next_wavefront_float(line, token, normal.z);
            }
            if (!complete) {
                report("%s: Cannot parse normal");
                continue;
            }
            if (!ok) {
                continue;
            }
            ensure_group();
            if (static_cast<std::int32_t>(data->normals.size()) > static_cast<std::int32_t>(MAXIMUM_VERTEX_COUNT)) {
                report("%s: too many vertices");
            } else {
                data->add_normal(normal);
            }
        } else if (token == "vt") {
            ObjectVector texture_coordinate = {.x = 0, .y = 0, .z = 0};
            auto complete = next_wavefront_token(line, token, true);
            if (complete) {
                texture_coordinate.x = static_cast<float>(fast_atof(token.c_str()));
                complete = next_wavefront_float(line, token, texture_coordinate.y);
            }
            if (!complete) {
                report("%s: Cannot parse texture coordinate");
            }
            texture_coordinate.z = 1.0f;
            if (next_wavefront_token(line, token, true)) {
                texture_coordinate.z = static_cast<float>(fast_atof(token.c_str()));
            }
            if (!ok) {
                continue;
            }
            ensure_group();
            if (static_cast<std::int32_t>(data->texture_coordinates.size()) > static_cast<std::int32_t>(MAXIMUM_VERTEX_COUNT)) {
                report("%s: too many vertices");
            } else {
                data->add_texture_coordinate(texture_coordinate);
            }
        } else if (token == "o" || token == "g") {
            auto const is_object = token == "o";
            trim(line);
            if (!next_wavefront_token(line, token, true)) {
                token.clear();
            }
            current_group = data->add_group(token, is_object);
        } else if (token == "f") {
            ObjectFace face;
            face.material_index = material_index;
            face.smoothing_group = smoothing_group;
            auto const position_count = static_cast<std::uint32_t>(data->positions.size());
            auto const texture_count = static_cast<std::uint32_t>(data->texture_coordinates.size());
            auto const normal_count = static_cast<std::uint32_t>(data->normals.size());
            while (next_wavefront_token(line, token, true)) {
                ObjectCorner corner = {};
                switch (parse_corner(token, position_count, texture_count, normal_count, corner)) {
                case CornerError::none:
                    face.add_corner(corner);
                    break;
                case CornerError::vertex_index:
                    report("%s: invalid v index");
                    break;
                case CornerError::texture_index:
                    report("%s: invalid vt index");
                    break;
                case CornerError::normal_index:
                    report("%s: invalid vn index");
                    break;
                case CornerError::face_syntax:
                    report("%s: Cannot parse face");
                    break;
                }
            }
            if (ok) {
                ensure_group();
                current_group->faces.push_back(face);
            }
        } else if (string_equals(token, "s")) {
            if (!next_wavefront_token(line, token, true)) {
                report_at_line("%s(%d): Cannot parse smooting group");
                continue;
            }
            smoothing_group = string_equals(token, "off") ? 0 : std::atoi(token.c_str());
        } else if (string_equals(token, "usemtl")) {
            trim(line);
            log_model_loader_message(loader, "%s: UseMTL: '%s'", file_name.c_str(), line.c_str());
            material_index = data->material_index(line);
        } else if (string_equals(token, "mtllib")) {
            trim(line);
            if (line.empty()) {
                report_at_line("%s(%d): Cannot parse 'mtllib': file name expected");
                continue;
            }
            log_model_loader_message(loader, "%s: MTLLIB '%s'", file_name.c_str(), line.c_str());
            FilePath library_path(directory);
            library_path.append_component(line.c_str());
            auto library_file = open_file(library_path);
            std::unique_ptr<ObjectMaterialLibrary> library;
            if (library_file != nullptr) {
                library = ObjectMaterialLibrary::parse(loader, job, library_file.get());
            }
            if (library == nullptr) {
                library.reset(new ObjectMaterialLibrary);
            }
            library->file_name.assign(line.c_str());
            data->add_material_library(library);
        } else {
            log_model_loader_message(loader, "%s: Unknown token '%s'", file_name.c_str(), token.c_str());
        }
    }
    reader.close();
    if (!ok) {
        result.reset();
    }
    return result;
}

}
