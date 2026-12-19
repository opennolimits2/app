#include "nolimits/external_ride_camera.hpp"

#include "engine/entity.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/various_types.hpp"

#include <algorithm>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
struct ExternalRideCameraHintOrder {
    bool operator()(ExternalRideCameraHint const& left, ExternalRideCameraHint const& right) const {
        return left.command_identifier < right.command_identifier;
    }
};
}

ExternalRideCamera::ExternalRideCamera() = default;

void ExternalRideCamera::set_button_help(PlayCommand command, std::string const& text) {
    auto const found = std::find_if(hints.begin(), hints.end(), [command](ExternalRideCameraHint const& hint) { return hint.command_identifier == command; });
    if (!text.empty()) {
        if (found != hints.end()) {
            found->text.assign(text);
            return;
        }
        auto const key = command;
        auto* const added = &hints.emplace_back(ExternalRideCameraHint{.command_identifier = key, .text = {}});
        added->text.assign(text);
        std::sort(hints.begin(), hints.end(), ExternalRideCameraHintOrder{});
        return;
    }
    if (found == hints.end()) {
        return;
    }
    hints.erase(found);
}

ExternalRideCamera::~ExternalRideCamera() = default;

void const* ExternalRideCamera::query_interface(void const* identifier) const {
    if (identifier == external_ride_camera_interface_identifier() || identifier == registerable_entity_object_interface_identifier()) {
        return this;
    }
    return engine::BaseObject::query_interface(identifier);
}

void ExternalRideCamera::set_matrix(engine::Matrix4x4<float> const& source) {
    engine::Matrix4x3rm<float> converted;
    engine::convert_to_matrix4x3rm(source, converted);
    matrix = converted;
    active = true;
}
}
