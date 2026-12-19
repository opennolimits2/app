#include "nolimits/bts_spike_vertical_coaster_style.hpp"

#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/xml.hpp"
#include "nolimits/bts_spike_vertical_spinning_car.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/coaster_styles.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/spinning_car.hpp"
#include "nolimits/track_style.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {
std::unique_ptr<NLTrain> BTSSpikeVerticalCoasterStyle::create_train(std::uint8_t car_count) {
    return create_average_train(car_count,
                                {.rear_gear_offset = [](CoasterStyle const&, double offset) { return offset + 0x1.2ccccccccccccp1 + 0x1.2ccccccccccccp1; },
                                 .first_carrier_offset = [](CoasterStyle const&) { return -1.15; },
                                 .second_carrier_offset = [](CoasterStyle const&) { return 1.2; },
                                 .make_extra_car = [](CoasterStyle const& style, std::shared_ptr<Car> const& car) -> std::shared_ptr<Car> {
                                     return std::shared_ptr<SpinningCar>(
                                         new BTSSpikeVerticalSpinningCar(car, &static_cast<BTSSpikeVerticalCoasterStyle const&>(style)));
                                 },
                                 .coupler_gap = 0.75,
                                 .first_coupling_offset = -1.08,
                                 .second_coupling_offset = 1.08});
}

void BTSSpikeVerticalCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_gear_edit_objects_except_third_gears(stack, gear, gear_index, gear_count);
}

void BTSSpikeVerticalCoasterStyle::complete_loading() {
    CoasterStyle::complete_loading();
    spin_engine = {.mass = 1350.0,
                   .max_rotation_speed = 8.5,
                   .moment_of_inertia = 2054.0,
                   .center_of_mass_shift_x = 1.8,
                   .rolling_resistance = 0.04};
    train_shape.alternative_eye_offset.z = 0;
    train_shape.alternative_eye_offset.x = 0;
    train_shape.alternative_eye_offset.y = 0;
    train_shape.alternative_eye_offset_used = true;
    train_shape.has_chassis_color = true;
}

void BTSSpikeVerticalCoasterStyle::load_extra_objects() {
    if (loaded == 0) {
        return;
    }
    engine::FilePath path;
    engine::FilePath const name("spikevertical_spin_engine.xml");
    path.assign(default_browser_directory());
    path.append_component(name.text.c_str());
    if (!engine::File::path_exists(path)) {
        path.assign(application_data_path());
        path.append_component(name.text.c_str());
        if (!engine::File::path_exists(path)) {
            path.assign(engine::application_directory());
            path.append_component(name.text.c_str());
        }
    }
    auto const file = engine::open_file(path);
    auto const* mass_source = "default";
    auto const* moment_of_inertia_source = "default";
    auto const* max_rotation_speed_source = "default";
    auto const* center_of_mass_shift_source = "default";
    auto const* rolling_resistance_source = "default";
    if (file != nullptr && file->exists()) {
        engine::JobState job_state;
        {
            std::string path_text;
            path.get_text(path_text);
            engine::log_notice("Spike vertical spinning engine config file detected: %s\n", path_text.c_str());
        }
        engine::XMLDocumentScope document_scope;
        auto& document = document_scope.document;
        auto const error = document.load(file.get());
        if (error != nullptr) {
            job_state.add_load_error(error);
        } else if (document.root == nullptr || document.root->name != "root") {
            job_state.add_path_error_formatted(path, "no <root> tag found");
        } else if (auto* const engine_tag = document.root->find_tag_element("spin_engine"); engine_tag == nullptr) {
            job_state.add_path_error_formatted(path, "no <spin_engine> tag found");
        } else {
            double value = 0;
            if (!engine_tag->get_tag_double("mass", value)) {
                engine::log_notice("mass tag not found");
            } else if (value > 0.0) {
                spin_engine.mass = value;
                mass_source = "custom";
            } else {
                engine::log_warning("invalid mass");
            }
            if (!engine_tag->get_tag_double("max_rotation_speed", value)) {
                engine::log_notice("max_rotation_speed tag not found");
            } else if (value > 0.0) {
                spin_engine.max_rotation_speed = value;
                max_rotation_speed_source = "custom";
            } else {
                engine::log_warning("invalid max_rotation_speed");
            }
            if (!engine_tag->get_tag_double("moment_of_inertia", value)) {
                engine::log_notice("moment_of_inertia tag not found");
            } else if (value > 0.0) {
                spin_engine.moment_of_inertia = value;
                moment_of_inertia_source = "custom";
            } else {
                engine::log_warning("invalid moment_of_inertia");
            }
            if (!engine_tag->get_tag_double("center_of_mass_shift_x", value)) {
                engine::log_notice("center_of_mass_shift_x tag not found");
            } else if (value > 0.0) {
                spin_engine.center_of_mass_shift_x = value;
                center_of_mass_shift_source = "custom";
            } else {
                engine::log_warning("invalid center_of_mass_shift_x");
            }
            if (!engine_tag->get_tag_double("const_friction", value)) {
                engine::log_notice("const_friction tag not found");
            } else if (value > 0.0) {
                spin_engine.rolling_resistance = value;
                rolling_resistance_source = "custom";
            } else {
                engine::log_warning("invalid const_friction");
            }
        }
    }
    engine::log_notice("SpikeVertical: Using %s mass: %g kg\n", mass_source, spin_engine.mass);
    engine::log_notice("SpikeVertical: Using %s moment of inertia: %g kg*m^2\n", moment_of_inertia_source, spin_engine.moment_of_inertia);
    engine::log_notice("SpikeVertical: Using %s max rotation speed: %g radians/s\n", max_rotation_speed_source, spin_engine.max_rotation_speed);
    engine::log_notice("SpikeVertical: Using %s center of mass shift x: %g m\n", center_of_mass_shift_source, spin_engine.center_of_mass_shift_x);
    engine::log_notice("SpikeVertical: Using %s rolling resistance coefficient: %g (1)\n", rolling_resistance_source, spin_engine.rolling_resistance);
}

engine::FilePath BTSSpikeVerticalCoasterStyle::style_file_name() const {
    return engine::FilePath("bts_spike_vertical_style.xml");
}

engine::FilePath BTSSpikeVerticalCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    if ((car_index & 1) != 0) {
        return engine::FilePath("car.lws");
    }
    return engine::FilePath("chassis.lwo");
}

engine::FilePath BTSSpikeVerticalCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 == 1) {
        return engine::FilePath("gear.lws");
    }
    if (car_index % 3 != 0) {
        return engine::FilePath("coupler");
    }
    return engine::FilePath("gear.lws");
}
}
