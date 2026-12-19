#include "nolimits/control_panel_label.hpp"

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace nolimits {
namespace {
constexpr std::int32_t scene_object_load_mode = 3;

char const* exact_label_file(std::string const& name) {
    if (name == "Brakes") {
        return "brakeslabel.png";
    }
    if (name == "Lift") {
        return "liftlabel.png";
    }
    if (name == "Dispatch") {
        return "dispatchlabel.png";
    }
    if (name == "Station") {
        return "stationlabel.png";
    }
    if (name == "Storage") {
        return "storagelabel.png";
    }
    if (name == "Forward") {
        return "forwardlabel.png";
    }
    return nullptr;
}

char const* equal_label_file(std::string const& name) {
    if (engine::string_equals(name, "Backward")) {
        return "backwardlabel.png";
    }
    if (engine::string_equals(name, "Switch Left")) {
        return "switchleftlabel.png";
    }
    if (engine::string_equals(name, "Switch Right")) {
        return "switchrightlabel.png";
    }
    if (engine::string_equals(name, "Automatic Block")) {
        return "automaticblocklabel.png";
    }
    if (engine::string_equals(name, "Manual Block")) {
        return "manualblocklabel.png";
    }
    if (engine::string_equals(name, "Automatic")) {
        return "automaticlabel.png";
    }
    if (engine::string_equals(name, "Maintenance")) {
        return "maintenancelabel.png";
    }
    return nullptr;
}
}

ControlPanelLabel build_control_panel_label(engine::JobState* job_state, Park* park, std::uint32_t color, std::string const* name,
                                            std::string const* texture_path, float first, float second, float third) {
    ControlPanelLabel label = {.position = {.x = first, .y = second, .z = third}};
    engine::FilePath label_path;
    engine::FilePath texture("base:data/coaster/controlpanel/3d/labels");
    auto const* file = exact_label_file(*name);
    if (file == nullptr) {
        file = equal_label_file(*name);
    }
    if (file != nullptr) {
        label_path.assign_text(file);
    } else if (!texture_path->empty()) {
        label_path.assign_string(*texture_path);
        auto const extension = label_path.extension();
        if (extension.compare(".png") != 0) {
            label_path.clear();
        }
    }
    if (label_path.text.empty()) {
        label_path.assign_text("whitelabel.png");
    }
    texture.append_path(label_path);
    engine::PackedColor const packed = {.channels = color};
    auto const luminance = packed.luminance(engine::LuminanceMode::rec709_linear);
    auto grey = luminance << 16;
    grey = (grey & 0x00ffffffU) | ((color >> 24) << 24);
    grey = (grey & 0xffff00ffU) | ((luminance & 0xffU) << 8);
    grey |= luminance;
    engine::Vector3<float> fractions;
    engine::PackedColor{.channels = grey}.linear_rgb_fractions(fractions);
    std::int32_t result = 0;
    std::shared_ptr<NLSceneObject> const scene_object = park->load_scene_object(
        *job_state, engine::FilePath("base:data/coaster/controlpanel/3d/labels/Button Label.nl2sco"), scene_object_load_mode, nullptr, &result);
    if (scene_object.get() == nullptr) {
        return label;
    }
    SceneObjectInstanceArguments arguments;
    {
        auto reference = scene_object.get()->create_instance(job_state, &arguments);
        std::swap(label.instance, reference);
    }
    auto* const instance = label.instance.get();
    if (instance == nullptr) {
        return label;
    }
    instance->set_user_texture(0, &texture);
    instance->set_user_color(0, true, color);
    instance->set_user_color(1, true, (fractions.x + fractions.y) + fractions.z > 1.5f ? 0xff000000U : 0xffffffffU);
    return label;
}
}
