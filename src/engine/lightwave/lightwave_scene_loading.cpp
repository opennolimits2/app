#include "engine/scene_model_loading.hpp"

#include "engine/allege.hpp"
#include "engine/buffered_text_reader.hpp"
#include "engine/fast_atof.hpp"
#include "engine/lightwave/layer_object_lws3.hpp"
#include "engine/lightwave/null_object_lws3.hpp"
#include "engine/string_tools.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#include <utility>

namespace engine {

namespace {

bool begins_with(std::string const& line, char const* prefix) {
    return starts_with(line.c_str(), prefix);
}

}

double parse_lightwave_scene_double(std::string const& text, std::uint64_t& position) {
    auto const size = text.size();
    auto index = position;
    auto negative = false;
    std::uint8_t character = ' ';
    if (size > index) {
        while (true) {
            auto const current = index;
            auto const next = index + 1;
            position = next;
            character = static_cast<std::uint8_t>(text[current]);
            if (is_digit(character) || character == '+' || character == '.') {
                index = next;
                break;
            }
            if (character == '-') {
                negative = true;
                if (size > next) {
                    position = current + 2;
                    character = static_cast<std::uint8_t>(text[current + 1]);
                    index = current + 2;
                } else {
                    index = next;
                }
                break;
            }
            index = next;
            if (size > next) {
                continue;
            }
            break;
        }
    }
    auto fraction = false;
    auto in_exponent = false;
    auto exponent_negative = false;
    std::int32_t exponent = 0;
    std::int32_t fraction_digits = 1;
    double value = 0.0;
    while (true) {
        if (is_digit(character)) {
            auto const digit = static_cast<std::int32_t>(character) - '0';
            if (fraction) {
                auto const scale = std::pow(10.0, static_cast<double>(fraction_digits));
                auto const part = static_cast<double>(digit) / scale;
                value = value + part;
                fraction_digits += 1;
            } else if (in_exponent) {
                exponent = exponent * 10 + digit;
            } else {
                auto const scaled = value * 10.0;
                value = scaled + static_cast<double>(digit);
            }
        } else if (character == '.') {
            fraction = true;
        } else if (fraction && (character & 0xdf) == 'E') {
            fraction = false;
            in_exponent = true;
        } else {
            auto const sign_position = in_exponent && exponent == 0;
            if (sign_position && character == '+') {
                exponent_negative = false;
                in_exponent = true;
            } else if (sign_position && character == '-') {
                exponent_negative = true;
                in_exponent = true;
            } else {
                if (index != 0) {
                    position = index - 1;
                }
                break;
            }
        }
        if (size <= index) {
            break;
        }
        position = index + 1;
        character = static_cast<std::uint8_t>(text[index]);
        index += 1;
    }
    if (negative) {
        value = -value;
    }
    if (exponent != 0) {
        auto const scale = std::pow(10.0, static_cast<double>(exponent_negative ? -exponent : exponent));
        value = value * scale;
    }
    return value;
}

std::int64_t parse_lightwave_scene_integer(std::string const& text, std::uint64_t& position) {
    auto const size = text.size();
    auto index = position;
    auto negative = false;
    std::uint8_t character = ' ';
    auto finish_without_digits = [&] {
        if (index != 0) {
            position = index - 1;
        }
        return std::int64_t{0};
    };
    if (size > index) {
        while (true) {
            auto const current = index;
            auto const next = index + 1;
            position = next;
            character = static_cast<std::uint8_t>(text[current]);
            if (is_digit(character) || character == '+') {
                index = next;
                break;
            }
            if (character == '-') {
                negative = true;
                if (size <= next) {
                    index = next;
                    return finish_without_digits();
                }
                position = current + 2;
                character = static_cast<std::uint8_t>(text[current + 1]);
                index = current + 2;
                break;
            }
            index = next;
            if (size > next) {
                continue;
            }
            break;
        }
    }
    if (!is_digit(character)) {
        return finish_without_digits();
    }
    std::uint64_t value = 0;
    while (true) {
        value = value * 10 + static_cast<std::uint64_t>(character - '0');
        if (size <= index) {
            break;
        }
        auto const next = index + 1;
        position = next;
        character = static_cast<std::uint8_t>(text[index]);
        index = next;
        if (is_digit(character)) {
            continue;
        }
        position = index - 1;
        break;
    }
    auto const signed_value = static_cast<std::int64_t>(value);
    return negative ? -signed_value : signed_value;
}

void read_lightwave_motion(void*, BufferedTextReader* reader, lightwave::Node_LWS3* node) {
    std::string line;
    reader->read_line(line);
    if (!begins_with(line, "NumChannels ")) {
        return;
    }
    line.erase(0, 12);
    auto const channels = std::atoi(line.c_str());
    if (channels < 1) {
        return;
    }
    for (std::int32_t channel = 0; channel != channels; ++channel) {
        reader->read_line(line);
        if (!begins_with(line, "Channel ")) {
            continue;
        }
        line.erase(0, 8);
        if (std::atoi(line.c_str()) != channel) {
            continue;
        }
        reader->read_line(line);
        if (!begins_with(line, "{ Envelope")) {
            continue;
        }
        reader->read_line(line);
        line.erase(0, 2);
        auto const key_count = std::atoi(line.c_str());
        auto envelope = std::make_unique<lightwave::Envelope_LWS3>(channel);
        envelope->allocate_keys(key_count);
        for (std::int32_t key_index = 0; key_index < key_count; ++key_index) {
            reader->read_line(line);
            if (!begins_with(line, "  Key ")) {
                continue;
            }
            std::uint64_t position = 6;
            auto* const key = &envelope->keys[key_index];
            key->value = parse_lightwave_scene_double(line, position);
            key->time = parse_lightwave_scene_double(line, position);
            key->shape = static_cast<std::uint8_t>(parse_lightwave_scene_integer(line, position));
            for (auto& shape_parameter : key->shape_parameters) {
                shape_parameter = parse_lightwave_scene_double(line, position);
            }
        }
        reader->read_line(line);
        if (begins_with(line, "  Behaviors ")) {
            std::uint64_t position = 0xc;
            auto const before = parse_lightwave_scene_integer(line, position);
            auto const after = parse_lightwave_scene_integer(line, position);
            if (static_cast<std::uint64_t>(before) <= 5) {
                envelope->pre_behavior = static_cast<lightwave::EnvelopeBehavior_LWS3>(before);
            }
            if (static_cast<std::uint64_t>(after) <= 5) {
                envelope->post_behavior = static_cast<lightwave::EnvelopeBehavior_LWS3>(after);
            }
        }
        reader->read_line(line);
        if (node != nullptr) {
            node->add_envelope(std::move(envelope));
        }
    }
}

void LightwaveScene::parse_commands(BufferedTextReader* reader) {
    LightwaveParentMap parents;
    lightwave::Node_LWS3* current_item = nullptr;
    lightwave::Light_LWS3* light = nullptr;
    lightwave::Camera_LWS3* camera = nullptr;
    lightwave::Bone_LWS3* bone = nullptr;
    lightwave::LayerObject_LWS3* layer = nullptr;
    std::string line;
    do {
        line.clear();
        reader->read_line(line);
        if (line.empty()) {
            continue;
        }
        std::uint64_t position = 0;
        if (begins_with(line, "FramesPerSecond ")) {
            position = 0x10;
            auto const frames = static_cast<float>(parse_lightwave_scene_double(line, position));
            if (frames > 0.0f) {
                frames_per_second = frames;
            }
        } else if (begins_with(line, "AddNullObject ")) {
            if (line.size() >= 0xf) {
                line.erase(0, 0xe);
            }
            auto* const object = add_object(std::make_unique<lightwave::NullObject_LWS3>(line));
            bone = nullptr;
            layer = nullptr;
            camera = nullptr;
            light = nullptr;
            current_item = object;
        } else if (begins_with(line, "LoadObjectLayer ")) {
            current_item = nullptr;
            position = 0x10;
            auto const layer_number = parse_lightwave_scene_integer(line, position);
            ASSERT(static_cast<std::uint64_t>(layer_number) < INT32_MAX);
            if (line.size() <= position) {
                bone = nullptr;
                layer = nullptr;
                camera = nullptr;
                light = nullptr;
                continue;
            }
            line.erase(0, position + 1);
            auto* const object = add_object(std::make_unique<lightwave::LayerObject_LWS3>(static_cast<std::int32_t>(layer_number), line));
            current_item = object;
            layer = object;
            bone = nullptr;
            camera = nullptr;
            light = nullptr;
        } else if (begins_with(line, "ShowObject ")) {
            position = 0xb;
            auto const visibility = parse_lightwave_scene_integer(line, position);
            auto const color = parse_lightwave_scene_integer(line, position);
            ASSERT(!outside_integer_range(visibility));
            ASSERT(!outside_integer_range(color));
            if (layer != nullptr) {
                layer->visibility = static_cast<std::int32_t>(visibility);
                layer->color = static_cast<std::int32_t>(color);
            }
        } else if (begins_with(line, "ObjectMotion")) {
            read_lightwave_motion(nullptr, reader, current_item);
        } else if (begins_with(line, "PivotPosition ")) {
            position = 0xe;
            auto const first = static_cast<float>(parse_lightwave_scene_double(line, position));
            auto const second = static_cast<float>(parse_lightwave_scene_double(line, position));
            auto const third = static_cast<float>(parse_lightwave_scene_double(line, position));
            if (current_item != nullptr) {
                current_item->pivot = {first, second, third};
            }
        } else if (begins_with(line, "AmbientColor ")) {
            position = 0xd;
            auto const first = static_cast<float>(parse_lightwave_scene_double(line, position));
            auto const second = static_cast<float>(parse_lightwave_scene_double(line, position));
            auto const third = static_cast<float>(parse_lightwave_scene_double(line, position));
            ambient_color = {first, second, third};
        } else if (begins_with(line, "AmbientIntensity ")) {
            position = 0x11;
            ambient_intensity = static_cast<float>(parse_lightwave_scene_double(line, position));
        } else if (line == "AddLight") {
            auto* const created = add_light(std::make_unique<lightwave::Light_LWS3>());
            bone = nullptr;
            camera = nullptr;
            light = created;
            current_item = created;
        } else if (begins_with(line, "LightName ")) {
            if (light != nullptr) {
                line.erase(0, 0xa);
                light->name = line;
            }
        } else if (begins_with(line, "LightType ")) {
            if (light != nullptr) {
                line.erase(0, 0xa);
                light->type = static_cast<lightwave::LightType_LWS3>(std::atoi(line.c_str()));
            }
        } else if (begins_with(line, "LightMotion")) {
            read_lightwave_motion(nullptr, reader, light);
        } else if (begins_with(line, "LightColor ")) {
            if (light != nullptr) {
                position = 0xb;
                auto const first = static_cast<float>(parse_lightwave_scene_double(line, position));
                auto const second = static_cast<float>(parse_lightwave_scene_double(line, position));
                auto const third = static_cast<float>(parse_lightwave_scene_double(line, position));
                light->color = {first, second, third};
            }
        } else if (begins_with(line, "LightIntensity ")) {
            if (light != nullptr) {
                position = 0xf;
                light->intensity = static_cast<float>(parse_lightwave_scene_double(line, position));
            }
        } else if (begins_with(line, "LightFalloffType ")) {
            if (light != nullptr) {
                position = 0x11;
                light->falloff_type = static_cast<lightwave::LightFalloffType_LWS3>(parse_lightwave_scene_integer(line, position));
            }
        } else if (begins_with(line, "LightRange ")) {
            if (light != nullptr) {
                position = 0xb;
                light->range = static_cast<float>(parse_lightwave_scene_double(line, position));
            }
        } else if (begins_with(line, "LightConeAngle ")) {
            if (light != nullptr) {
                position = 0xf;
                light->cone_angle = static_cast<float>(parse_lightwave_scene_double(line, position));
            }
        } else if (begins_with(line, "LightEdgeAngle ")) {
            if (light != nullptr) {
                position = 0xf;
                light->edge_angle = static_cast<float>(parse_lightwave_scene_double(line, position));
            }
        } else if (begins_with(line, "AddCamera")) {
            auto* const created = add_camera(std::make_unique<lightwave::Camera_LWS3>());
            bone = nullptr;
            light = nullptr;
            camera = created;
            current_item = created;
        } else if (begins_with(line, "CameraName ")) {
            if (camera != nullptr) {
                line.erase(0, 0xb);
                camera->name = line;
            }
        } else if (begins_with(line, "CameraMotion")) {
            read_lightwave_motion(nullptr, reader, camera);
        } else if (begins_with(line, "ParentItem ")) {
            if (current_item == nullptr) {
                continue;
            }
            position = 0xb;
            std::uint32_t reference = 0;
            if (line.size() >= position + 8) {
                auto const start = position;
                for (std::uint64_t offset = 0; offset < 8; ++offset) {
                    reference = hexadecimal_step(reference, static_cast<std::int8_t>(line[start + offset]));
                    position = start + offset + 1;
                }
            }
            parents[current_item] = reference;
        } else if (begins_with(line, "AddBone")) {
            auto* const created = add_bone(std::make_unique<lightwave::Bone_LWS3>());
            camera = nullptr;
            light = nullptr;
            bone = created;
            current_item = created;
        } else if (begins_with(line, "BoneName ")) {
            if (bone != nullptr) {
                line.erase(0, 9);
                bone->name = line;
            }
        } else if (begins_with(line, "BoneWeightMapName ")) {
            if (bone != nullptr) {
                line.erase(0, 0x12);
                bone->weight_map_name = line;
            }
        }
    } while (reader->consumed != reader->file_size);
    resolve_parents(&parents);
}

}
