#include "nolimits/coaster_style.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/vector.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/a_steering_parameters.hpp"
#include "nolimits/average_balanced_car.hpp"
#include "nolimits/back_balanced_car.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/coaster_styles.hpp"
#include "nolimits/coupler_gear.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_model_materials.hpp"
#include "nolimits/flyer_car_parameters.hpp"
#include "nolimits/front_balanced_car.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/section.hpp"
#include "nolimits/simple_steering_gear.hpp"
#include "nolimits/simple_steering_parameters.hpp"
#include "nolimits/station_parameters.hpp"
#include "nolimits/storage_parameters.hpp"
#include "nolimits/style_xml_flags.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_tunnel.hpp"
#include "nolimits/train.hpp"
#include "nolimits/train_assembly.hpp"
#include "nolimits/transfer_parameters.hpp"
#include "nolimits/tunnel_parameters.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
namespace {
bool default_coaster_style_preloaded = false;
}

double CoasterStyle::limit_four_dimensional_parameter(double parameter, double center) const {
    if (!four_dimensional_limited) {
        return parameter;
    }
    auto const offset = parameter - center;
    auto const upper_limited = offset < four_dimensional_maximum_offset ? offset : four_dimensional_maximum_offset;
    auto const limited = offset > four_dimensional_minimum_offset ? upper_limited : four_dimensional_minimum_offset;
    return limited + center;
}

void CoasterStyle::apply_four_dimensional_rotation(double, double, engine::Matrix4x3rm<float>&) const {}

void CoasterStyle::add_gear_edit_objects(EditObjectMatrixStack*, Gear const*, std::uint64_t, std::uint64_t) const {}

void CoasterStyle::add_car_edit_objects(EditObjectMatrixStack*, Car const*, std::uint64_t, std::uint64_t) const {}

std::unique_ptr<NLTrain> CoasterStyle::create_train(std::uint8_t) {
    return nullptr;
}

engine::FilePath CoasterStyle::car_object_name(std::int32_t, std::int32_t) const {
    return {};
}

engine::FilePath CoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return {};
}

engine::FilePath CoasterStyle::car_modules_file_name(std::int32_t, std::int32_t) const {
    return {};
}

engine::FilePath CoasterStyle::gear_modules_file_name(std::int32_t, std::int32_t) const {
    return {};
}

void CoasterStyle::load_extra_objects() {}

void CoasterStyle::register_prefabs() const {}

void CoasterStyle::station_platform_parts(std::int32_t, std::vector<StationPlatformPart>& parts) const {
    parts.clear();
}

void CoasterStyle::station_seat_locker_parts(std::int32_t, std::vector<StationSeatLockerPart>& parts) const {
    parts.clear();
}

bool CoasterStyle::is_brake_blocked(SectionSettings const*) const {
    return false;
}

bool CoasterStyle::is_slot_excluded(Segment const*, double, double) const {
    return false;
}

bool CoasterStyle::apply_default_colors(CoasterStyleSettings*) const {
    return false;
}

std::int32_t CoasterStyle::car_texture_count() const {
    engine::FilePath name;
    engine::FilePath path;
    std::int32_t index = 1;
    while (true) {
        auto texture = car_texture_file_name(index);
        name.assign_moved(texture);
        path.assign(name);
        auto const first_character = path.text.empty() ? '\0' : path.text.front();
        if (first_character != '/' && path.protocol_separator() == -1) {
            path.assign(car_textures);
            path.append_path(name);
        }
        if (!engine::File::path_exists(path)) {
            return index - 1;
        }
        ++index;
        if (index == 100) {
            return 99;
        }
    }
}

bool CoasterStyle::option_texts(std::uint32_t index, std::string* name, std::string* text) const {
    if (options.size() <= index) {
        return false;
    }
    auto const& option = options[index];
    name->assign(option.name);
    text->assign(option.caption);
    return true;
}

double CoasterStyle::mapped_four_dimensional_parameter(double, double) const {
    return 0;
}

engine::FilePath CoasterStyle::style_file_name() const {
    return {};
}

void CoasterStyle::complete_loading() {}

template <auto object_name_method, auto modules_file_name_method>
SlotModuleLists CoasterStyle::load_slot_module_lists(engine::JobState* job_state, OptionNames const* option_names, std::int32_t car_index,
                                                       std::int32_t car_count) const {
    SlotModuleLists lists;
    auto module_name = (this->*object_name_method)(car_index, car_count);
    if (!module_name.text.empty()) {
        engine::Vector3<float> translation;
        lists.modules.emplace_back(module_name, translation);
        return lists;
    }
    {
        auto modules_file_name = (this->*modules_file_name_method)(car_index, car_count);
        module_name.assign_moved(modules_file_name);
    }
    if (!module_name.text.empty()) {
        lists.load(*job_state, data_folder, module_name, option_names);
    }
    return lists;
}

SlotModuleLists CoasterStyle::load_car_modules(engine::JobState* job_state, OptionNames const* options, std::int32_t car_index,
                                                 std::int32_t car_count) const {
    return load_slot_module_lists<&CoasterStyle::car_object_name, &CoasterStyle::car_modules_file_name>(job_state, options, car_index, car_count);
}

SlotModuleLists CoasterStyle::load_gear_modules(engine::JobState* job_state, OptionNames const* options, std::int32_t car_index,
                                                  std::int32_t car_count) const {
    return load_slot_module_lists<&CoasterStyle::gear_object_name, &CoasterStyle::gear_modules_file_name>(job_state, options, car_index, car_count);
}

void CoasterStyle::ensure_loading_completed() {
    if (loading_completed) {
        return;
    }
    loading_completed = true;
    load_extra_objects();
}

void CoasterStyle::load(engine::JobState& job_state) {
    auto path = style_file_name();
    if (path.text.empty()) {
        return;
    }
    if (path.text[0] != '/' && path.protocol_separator() == -1) {
        engine::FilePath folder("base:data/coasterstyles");
        folder.append_path(path);
        path.swap(folder);
    }
    auto const saved_train_type = train_shape.train_type;
    if (!parse_style_file(job_state, path, optional_style_file)) {
        return;
    }
    train_shape.train_type = saved_train_type;
    track_style = TrackStyle::find(default_track_style_id, true);
    coaster_and_track_style_consts = find_coaster_and_track_style_consts();
    complete_loading();
}

bool CoasterStyle::is_style_option_valid(char const* name) {
    for (auto const& option : options) {
        if (option.name == name) {
            return true;
        }
    }
    return false;
}

void assign_coaster_style_option_names(std::vector<std::string>& names, std::string const* first, std::string const* last) {
    names.assign(first, last);
}

void preload_default_coaster_style() {
    auto& preloaded = default_coaster_style_preloaded;
    if (preloaded) {
        return;
    }
    preloaded = true;
    auto const style = find_coaster_style(CoasterStyleId::mountain_innovations_rollbob, false);
    if (style != nullptr && style->loaded != 0) {
        style.get()->register_prefabs();
    }
}

CoasterStyle::CoasterStyle(CoasterStyleId style_id, TrackStyleId default_track_style_id, TrainBuilderType train_type, bool optional_style_file)
    : preview(engine::gui::BitmapPreviewLoader::no_preview_image_path()), style_id(style_id), default_track_style_id(default_track_style_id), optional_style_file(optional_style_file) {
    above_terrain_vertex_height = 1.0;
    tunnel.rect_width = 4.0f;
    tunnel.rect_height = 4.0f;
    tunnel.rect_center_x = 0;
    tunnel.rect_center_y = 0;
    tunnel.round_radius = 2.0f;
    tunnel.round_center_x = 0;
    tunnel.round_center_y = 0;
    tunnel.rect_force_banking = false;
    station.reset();
    storage = {.half_x = 1.5, .lower_y = -1.0, .upper_y = 2.8};
    for (auto* catwalk : {&lift_catwalk, &other_catwalk}) {
        catwalk->step_x = 1.0;
        catwalk->step_y = 0;
        catwalk->step_width = 1.0;
        catwalk->band_m_support = nullptr;
        catwalk->eurofighter_support = nullptr;
        catwalk->box4d_support = nullptr;
        catwalk->left_steel_catwalk = true;
        catwalk->right_steel_catwalk = true;
        catwalk->double_railing = false;
        catwalk->center_floor = false;
        catwalk->top_floor = false;
        catwalk->bminv_center_floor = false;
        catwalk->spike_vertical = false;
    }
    transfer.switch_y = -0.2;
    transfer.y = -0.2;
    transfer.extra_width = 1.2;
    transfer.track_mount_y = 0;
    transfer.track_mount = false;
    default_heartline_offset_source = HeartlineOffsetSource::style_heartline;
    new_specular = false;
    four_dimensional_minimum_offset = 0;
    four_dimensional_maximum_offset = 0;
    available_in_demo = false;
    loaded = 0;
    has_flyer_car_ride_control = false;
    four_dimensional = false;
    four_dimensional_limited = false;
    loading_completed = false;
    train_shape.train_type = train_type;
}

CoasterStyle::~CoasterStyle() = default;

void CoasterStyle::add_gear_edit_objects_except_third_gears(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                              std::uint64_t gear_count) const {
    if (static_cast<std::int32_t>(gear_index) % 3 == 2) {
        return;
    }
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void CoasterStyle::add_triangle_wheel_gear_edit_objects_except_third_gears(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                                             std::uint64_t gear_count) const {
    if (static_cast<std::int32_t>(gear_index) % 3 == 2) {
        return;
    }
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

namespace {
constexpr double MINIMUM_ABOVE_TERRAIN_VERTEX_HEIGHT = 0.1;

struct UsedInScope {
    engine::JobStateContent& content;

    UsedInScope(engine::JobState& job_state, engine::FilePath const& path) : content(job_state.content()) {
        content.used_in.push_back(path);
    }

    ~UsedInScope() {
        if (!content.used_in.empty()) {
            content.used_in.pop_back();
        }
    }

    UsedInScope(UsedInScope const&) = delete;
    UsedInScope& operator=(UsedInScope const&) = delete;
};

bool style_file_available(bool optional_file, engine::FilePath const& full_path) {
    if (optional_file) {
        return engine::File::path_exists(full_path);
    }
    return true;
}
}

void CoasterStyle::read_text_path(engine::XMLTagElement& tag, engine::FilePath& path, std::string& text) {
    tag.get_text(text);
    path.set_text(text.c_str());
}

void CoasterStyle::read_options(engine::XMLTagElement const& style_tag, std::vector<CoasterStyleOption>& parsed_options) {
    auto iterator = style_tag.tag_elements("styleoption");
    while (auto* const option_tag = iterator.next()) {
        CoasterStyleOption option;
        if (!option_tag->get_attribute("id", option.name)) {
            continue;
        }
        if (!option_tag->get_attribute("caption", option.caption)) {
            continue;
        }
        if (option.name.empty() || option.caption.empty()) {
            continue;
        }
        if (!engine::is_identifier(option.name.c_str())) {
            continue;
        }
        parsed_options.push_back(option);
    }
}

bool CoasterStyle::parse_style_file(engine::JobState& job_state, engine::FilePath& path, bool optional_file) {
    engine::FilePath full_path;
    std::string text;
    loaded = 0;
    if (path.text.c_str()[0] == '/' || path.protocol_separator() != -1) {
        full_path.assign(path);
    } else {
        full_path.assign(data_folder);
        full_path.append_path(path);
    }
    if (!style_file_available(optional_file, full_path)) {
        return false;
    }
    auto const file = job_state.open_file(full_path, false);
    if (file == nullptr) {
        return loaded != 0;
    }
    UsedInScope const used_in_scope(job_state, full_path);
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    auto error = document.load(file.get());
    if (error != nullptr) {
        job_state.add_load_error(error);
        return loaded != 0;
    }
    if (document.root == nullptr || document.root->name != "root") {
        job_state.add_path_error_formatted(full_path, "no <root> tag found");
        return loaded != 0;
    }
    auto* const style_tag = document.root->find_tag_element("coasterstyle");
    if (style_tag == nullptr) {
        job_state.add_path_error_formatted(full_path, "no <coasterstyle> tag found");
        return loaded != 0;
    }
    loaded = 1;
    if (auto* const name_tag = style_tag->find_tag_element("name")) {
        name_tag->get_text(name);
    }
    if (auto* const data_folder_tag = style_tag->find_tag_element("datafolder")) {
        read_text_path(*data_folder_tag, data_folder, text);
    }
    if (auto* const car_textures_tag = style_tag->find_tag_element("cartextures")) {
        read_text_path(*car_textures_tag, car_textures, text);
    }
    if (auto* const comment_tag = style_tag->find_tag_element("comment")) {
        comment_tag->get_text(comment);
    }
    if (auto* const preview_tag = style_tag->find_tag_element("preview")) {
        if (preview_tag->get_text(text)) {
            preview.set_text(text.c_str());
        } else {
            auto default_preview = engine::gui::BitmapPreviewLoader::no_preview_image_path();
            preview.assign_moved(default_preview);
        }
    }
    style_tag->get_tag_double("aboveterrainvertexh", above_terrain_vertex_height);
    if (above_terrain_vertex_height < MINIMUM_ABOVE_TERRAIN_VERTEX_HEIGHT) {
        above_terrain_vertex_height = MINIMUM_ABOVE_TERRAIN_VERTEX_HEIGHT;
    }
    auto heartlined_by_default = default_heartline_offset_source == HeartlineOffsetSource::style_heartline;
    style_tag->get_tag_bool("heartlinedbydefault", heartlined_by_default);
    default_heartline_offset_source = heartlined_by_default ? HeartlineOffsetSource::style_heartline : HeartlineOffsetSource::center_of_rails;
    read_flag(*style_tag, "availableindemo", available_in_demo);
    read_flag(*style_tag, "newspecular", new_specular);
    if (auto* const lift_tag = style_tag->find_tag_element("lift")) {
        if (auto* const catwalk_tag = lift_tag->find_tag_element("catwalk")) {
            lift_catwalk.parse(&job_state, *catwalk_tag);
        }
    }
    if (auto* const other_tag = style_tag->find_tag_element("other")) {
        if (auto* const catwalk_tag = other_tag->find_tag_element("catwalk")) {
            other_catwalk.parse(&job_state, *catwalk_tag);
        }
    }
    if (auto* const tunnel_tag = style_tag->find_tag_element("tunnel")) {
        tunnel.parse(&job_state, *tunnel_tag);
    }
    if (auto* const station_tag = style_tag->find_tag_element("station")) {
        station.parse(&job_state, *station_tag);
    }
    read_options(*style_tag, options);
    if (auto* const storage_tag = style_tag->find_tag_element("storage")) {
        storage.parse(&job_state, *storage_tag);
    }
    if (auto* const transfer_tag = style_tag->find_tag_element("transfer")) {
        transfer.parse(&job_state, *transfer_tag);
    }
    auto* const train_tag = style_tag->find_tag_element("train");
    if (train_tag == nullptr) {
        return loaded != 0;
    }
    train_shape.parse(job_state, *train_tag);
    if (auto* const a_steering_tag = train_tag->find_tag_element("asteering")) {
        train_shape.a_steering.parse(&job_state, *a_steering_tag);
    }
    if (auto* const simple_steering_tag = train_tag->find_tag_element("simplesteering")) {
        train_shape.simple_steering.parse(&job_state, *simple_steering_tag);
    }
    return loaded != 0;
}

std::unique_ptr<NLTrain> CoasterStyle::create_simple_steering_coupled_train(std::uint8_t car_count, SimpleSteeringTrainParameters const& parameters) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    std::shared_ptr<Gear> front_gear;
    std::shared_ptr<Gear> rear_gear;
    std::shared_ptr<Gear> coupler;
    std::shared_ptr<Car> car;
    auto const count = std::max<std::int32_t>(car_count, 1);
    auto offset = 0.0;
    auto index = 0;
    for (;;) {
        auto const car_index = index + 1;
        front_gear = make_simple_steering_gear(car_index);
        train->add_gear(front_gear, offset);
        rear_gear = make_simple_steering_gear(car_index);
        offset = train_shape.simple_steering.gear_offset_z + offset;
        train->add_gear(rear_gear, offset);
        car = parameters.make_car(car_index);
        attach_gears(*car, front_gear, rear_gear);
        train->add_car(car);
        if (coupler != nullptr) {
            auto& previous_coupler = *static_cast<CouplerGear*>(coupler.get());
            previous_coupler.coupled_cars[0] = car;
            previous_coupler.coupling_offsets[0] = parameters.first_coupling_offset;
        }
        if (static_cast<std::uint32_t>(index) < static_cast<std::uint32_t>(count - 1)) {
            coupler = make_coupler_gear(index + 2, train_shape.third_trace_height);
            offset = offset + parameters.coupler_gap;
            train->add_gear(coupler, offset);
            auto& next_coupler = *static_cast<CouplerGear*>(coupler.get());
            next_coupler.coupled_cars[1] = car;
            offset = offset + parameters.coupler_run;
            next_coupler.coupling_offsets[1] = parameters.second_coupling_offset;
        }
        index = car_index;
        if (count == car_index) {
            break;
        }
    }
    return train;
}

std::unique_ptr<NLTrain> CoasterStyle::create_average_train(std::uint8_t car_count, AverageTrainParameters const& parameters) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    std::shared_ptr<Gear> coupler;
    auto const count = std::max<std::int32_t>(car_count, 1);
    auto offset = 0.0;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const car_index = index + 1;
        auto const front_gear = make_simple_steering_gear(car_index);
        train->add_gear(front_gear, offset);
        auto const rear_gear = make_simple_steering_gear(car_index);
        offset = parameters.rear_gear_offset(*this, offset);
        train->add_gear(rear_gear, offset);
        auto const car = std::shared_ptr<Car>(std::make_shared<AverageBalancedCar>(car_index));
        attach_gears(*car, front_gear, rear_gear);
        train->add_car(car);
        if (parameters.first_carrier_offset != nullptr) {
            link_simple_carrier(*front_gear, car, parameters.first_carrier_offset(*this));
            link_simple_carrier(*rear_gear, car, parameters.second_carrier_offset(*this));
        }
        if (coupler != nullptr) {
            auto& previous_coupler = *static_cast<CouplerGear*>(coupler.get());
            previous_coupler.coupled_cars[0] = car;
            previous_coupler.coupling_offsets[0] = parameters.first_coupling_offset;
        }
        if (parameters.make_extra_car != nullptr) {
            front_gear->lock_car_index = train->add_car(parameters.make_extra_car(*this, car));
        }
        if (index < count - 1) {
            coupler = make_coupler_gear(index + 2, train_shape.third_trace_height);
            offset = offset + parameters.coupler_gap;
            train->add_gear(coupler, offset);
            auto& next_coupler = *static_cast<CouplerGear*>(coupler.get());
            next_coupler.coupled_cars[1] = car;
            offset = offset + parameters.coupler_gap;
            next_coupler.coupling_offsets[1] = parameters.second_coupling_offset;
        }
    }
    return train;
}

float CoasterStyle::tunnel_opening_area(TunnelType state) const {
    switch (state) {
    case TunnelType::steel:
    case TunnelType::round_concrete:
    case TunnelType::virtual_tunnel:
    case TunnelType::virtual_tunnel_without_sound: {
        auto const radius_squared = tunnel.round_radius * tunnel.round_radius;
        return static_cast<float>(radius_squared * engine::radians(180.0));
    }
    case TunnelType::wooden:
    case TunnelType::rectangular_concrete:
        return tunnel.rect_width * tunnel.rect_height;
    case TunnelType::none:
        return 0;
    }
    return 0;
}

std::shared_ptr<Gear> CoasterStyle::make_a_steering_gear(std::int32_t index, double half_bogie_spacing, double steering_bar_offset_z) const {
    auto const& steering = train_shape.a_steering;
    return make_steering_gear(index, steering.has_steering_bar, steering.switch_pitch_pivot, half_bogie_spacing, steering.coupler_offset,
                              track_style->core.track_width, steering.yaw_offset_x, steering.pitch_offset_y, steering.steering_bar_offset_x,
                              steering_bar_offset_z);
}

std::shared_ptr<Gear> CoasterStyle::make_simple_steering_gear(std::int32_t index) const {
    auto const& simple = train_shape.simple_steering;
    return std::make_shared<SimpleSteeringGear>(index, simple.half_wheel_offset_z, simple.coupler_offset, track_style->core.track_width,
                                                  simple.pitch_offset_y);
}

namespace {
constexpr std::int32_t MINIMUM_LOOP_END = 2;

void link_simple_linked_car(Gear& gear, std::shared_ptr<Car> const& car, double offset) {
    static_cast<SimpleSteeringGear&>(gear).set_linked_car(car, offset);
}
}

std::shared_ptr<Car> CoasterStyle::make_first_car(std::int32_t index) const {
    if (train_shape.flyer_type != FlyerType::band_m_flyer) {
        return make_front_balanced_car(index);
    }
    return std::make_shared<BAndMFlyerCar<FrontBalancedCar>>(index, &train_shape.flyer_car_parameters);
}

std::shared_ptr<Car> CoasterStyle::make_following_car(std::int32_t first_index, std::int32_t counter) const {
    auto const index = first_index + counter;
    switch (train_shape.flyer_type) {
    case FlyerType::vekoma_flyer:
        return std::make_shared<VekomaFlyerCar<BackBalancedCar>>(index, &train_shape.flyer_car_parameters);
    case FlyerType::band_m_flyer:
        return std::make_shared<BAndMFlyerCar<BackBalancedCar>>(index, &train_shape.flyer_car_parameters);
    case FlyerType::swinging_car:
        return std::make_shared<SwingingCar<BackBalancedCar>>(index, &train_shape.swinging_car_parameters);
    case FlyerType::arrow_4d_car:
        return std::make_shared<Arrow4DCar<BackBalancedCar>>(counter);
    case FlyerType::vekoma_mk1102_car:
        return std::make_shared<VekomaMK1102Car<BackBalancedCar>>(counter);
    default:
        return make_back_balanced_car(index);
    }
}

std::shared_ptr<Car> CoasterStyle::make_front_car(std::int32_t index) const {
    if (train_shape.flyer_type != FlyerType::swinging_car) {
        return make_front_balanced_car(index);
    }
    return std::make_shared<SwingingCar<FrontBalancedCar>>(index, &train_shape.swinging_car_parameters);
}

std::shared_ptr<Car> CoasterStyle::make_type_one_following_car(std::int32_t index) const {
    if (train_shape.flyer_type != FlyerType::swinging_car) {
        return make_back_balanced_car(index);
    }
    return std::make_shared<SwingingCar<BackBalancedCar>>(index, &train_shape.swinging_car_parameters);
}

std::shared_ptr<Car> CoasterStyle::make_type_four_front_car(std::int32_t index) const {
    switch (train_shape.flyer_type) {
    case FlyerType::swinging_car:
        return std::make_shared<SwingingCar<FrontBalancedCar>>(index, &train_shape.swinging_car_parameters);
    case FlyerType::arrow_4d_car:
        return std::make_shared<Arrow4DCar<FrontBalancedCar>>(index);
    case FlyerType::vekoma_mk1102_car:
        return std::make_shared<VekomaMK1102Car<FrontBalancedCar>>(index);
    default:
        return make_front_balanced_car(index);
    }
}

std::unique_ptr<NLTrain> CoasterStyle::create_simple_steering_train(std::int32_t car_count) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    auto const& simple = train_shape.simple_steering;
    std::shared_ptr<Gear> previous_gear;
    std::shared_ptr<Gear> current_gear;
    std::shared_ptr<Car> car;
    std::shared_ptr<Car> extra_car;
    previous_gear = make_simple_steering_gear(1);
    train->add_gear(previous_gear, 0.0);
    if (car_count >= 1) {
        auto accumulated_offset = 0.0;
        for (std::int32_t zero_based = 0, counter = 1; zero_based != car_count; ++zero_based, ++counter) {
            auto const last = car_count == counter;
            auto const spacing = last ? simple.zero_gear_offset_z : simple.gear_offset_z;
            current_gear = make_simple_steering_gear(last ? -1 : zero_based + 2);
            if (last) {
                current_gear->coupled_at_pivot = true;
            }
            accumulated_offset = accumulated_offset + spacing;
            train->add_gear(current_gear, accumulated_offset);
            car = make_front_car(counter);
            attach_gears(*car, previous_gear, current_gear);
            link_simple_carrier(*previous_gear, car, 0.0);
            train->add_car(car);
            if (last) {
                extra_car = make_back_balanced_car(-1);
                attach_gears(*extra_car, previous_gear, current_gear);
                link_simple_carrier(*current_gear, extra_car, 0.0);
                train->add_car(extra_car);
            }
            previous_gear = current_gear;
        }
    }
    return train;
}

std::unique_ptr<NLTrain> CoasterStyle::create_type_one_train(std::int32_t car_count) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    auto const& simple = train_shape.simple_steering;
    std::shared_ptr<Gear> previous_gear;
    std::shared_ptr<Gear> rear_gear;
    std::shared_ptr<Car> loop_car;
    std::shared_ptr<Car> first_car;
    first_car = make_front_balanced_car(0);
    previous_gear = make_simple_steering_gear(0);
    previous_gear->coupled_at_pivot = true;
    train->add_gear(previous_gear, 0.0);
    link_simple_carrier(*previous_gear, first_car, 0.0);
    rear_gear = make_simple_steering_gear(1);
    auto accumulated_offset = simple.zero_gear_offset_z + 0.0;
    train->add_gear(rear_gear, accumulated_offset);
    attach_gears(*first_car, previous_gear, rear_gear);
    train->add_car(first_car);
    if (car_count >= 1) {
        accumulated_offset = accumulated_offset + simple.gear_offset_z;
        for (std::int32_t zero_based = 0; zero_based != car_count; ++zero_based) {
            if (rear_gear == nullptr) {
                rear_gear = make_simple_steering_gear(zero_based + 1);
                train->add_gear(rear_gear, accumulated_offset);
                accumulated_offset = accumulated_offset + simple.gear_offset_z;
            }
            loop_car = make_type_one_following_car(zero_based + 1);
            if (zero_based == 0) {
                link_simple_linked_car(*previous_gear, loop_car, -simple.zero_gear_offset_z);
            }
            attach_gears(*loop_car, previous_gear, rear_gear);
            link_simple_carrier(*rear_gear, loop_car, 0.0);
            train->add_car(loop_car);
            previous_gear = rear_gear;
            rear_gear.reset();
        }
    }
    return train;
}

std::unique_ptr<NLTrain> CoasterStyle::create_type_four_train(std::int32_t car_count) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    auto const& steering = train_shape.a_steering;
    std::shared_ptr<Gear> previous_gear;
    std::shared_ptr<Gear> current_gear;
    std::shared_ptr<Car> car;
    std::shared_ptr<Car> extra_car;
    previous_gear = make_a_steering_gear(1, steering.half_wheel_offset_z, steering.steering_bar_offset_z);
    train->add_gear(previous_gear, 0.0);
    if (car_count >= 1) {
        auto accumulated_offset = 0.0;
        for (std::int32_t counter = 1; counter != car_count + 1; ++counter) {
            auto const last = counter == car_count;
            auto const bar_offset_z =
                !last || steering.mirrored_zero_gear_steering_bar == 0 ? steering.steering_bar_offset_z : -steering.steering_bar_offset_z;
            auto const spacing = last ? steering.zero_gear_offset_z : steering.gear_offset_z;
            current_gear = make_a_steering_gear(last ? -1 : counter + 1, steering.half_wheel_offset_z, bar_offset_z);
            if (last) {
                current_gear->coupled_at_pivot = true;
            }
            accumulated_offset = accumulated_offset + spacing;
            train->add_gear(current_gear, accumulated_offset);
            car = make_type_four_front_car(counter);
            attach_gears(*car, previous_gear, current_gear);
            link_carrier(*previous_gear, car, 0.0);
            train->add_car(car);
            if (last) {
                extra_car = make_back_balanced_car(-1);
                attach_gears(*extra_car, previous_gear, current_gear);
                link_carrier(*current_gear, extra_car, 0.0);
                train->add_car(extra_car);
            }
            previous_gear = current_gear;
        }
    }
    return train;
}

std::unique_ptr<NLTrain> CoasterStyle::create_a_steering_train(std::int32_t car_count) {
    auto const has_zero_car = train_shape.has_zero_car || train_shape.has_steering_zero_car;
    auto const first_index = has_zero_car ? 0 : 1;
    auto const loop_end = std::max(has_zero_car ? car_count + 1 : car_count, MINIMUM_LOOP_END);
    auto train = std::make_unique<NLTrain>(shared_from_this());
    auto const& steering = train_shape.a_steering;
    std::shared_ptr<Gear> previous_gear;
    std::shared_ptr<Gear> rear_gear;
    std::shared_ptr<Car> loop_car;
    std::shared_ptr<Car> first_car;
    first_car = make_first_car(first_index);
    auto const zero_gear_bar_z = steering.mirrored_zero_gear_steering_bar == 0 ? steering.steering_bar_offset_z : -steering.steering_bar_offset_z;
    previous_gear = make_a_steering_gear(first_index, steering.half_wheel_offset_z, zero_gear_bar_z);
    previous_gear->coupled_at_pivot = true;
    train->add_gear(previous_gear, 0.0);
    auto accumulated_offset = steering.zero_gear_offset_z;
    link_carrier(*previous_gear, first_car, 0.0);
    rear_gear = make_a_steering_gear(first_index + 1, steering.half_wheel_offset_z,
                                                                     steering.steering_bar_offset_z);
    accumulated_offset = accumulated_offset + 0.0;
    train->add_gear(rear_gear, accumulated_offset);
    auto const gear_spacing = steering.gear_offset_z;
    attach_gears(*first_car, previous_gear, rear_gear);
    train->add_car(first_car);
    accumulated_offset = accumulated_offset + gear_spacing;
    for (std::int32_t counter = 1; loop_end != counter; ++counter) {
        if (rear_gear == nullptr) {
            rear_gear = make_a_steering_gear(first_index + counter, steering.half_wheel_offset_z, steering.steering_bar_offset_z);
            train->add_gear(rear_gear, accumulated_offset);
            accumulated_offset = accumulated_offset + steering.gear_offset_z;
        }
        loop_car = make_following_car(first_index, counter);
        attach_gears(*loop_car, previous_gear, rear_gear);
        link_carrier(*rear_gear, loop_car, 0.0);
        train->add_car(loop_car);
        previous_gear = rear_gear;
        rear_gear.reset();
    }
    return train;
}

std::unique_ptr<NLTrain> CoasterStyle::build_train(std::uint8_t car_count) {
    auto const count = train_shape.fixed_car_count ? train_shape.typical_car_count : car_count;
    switch (train_shape.train_type) {
    case TrainBuilderType::type_one:
        return create_type_one_train(count);
    case TrainBuilderType::simple_steering:
        return create_simple_steering_train(count);
    case TrainBuilderType::a_steering:
        return create_a_steering_train(count);
    case TrainBuilderType::type_four:
        return create_type_four_train(count);
    case TrainBuilderType::generic: {
        auto train = create_train(count);
        ASSERT(train != nullptr);
        return train;
    }
    default:
        engine::Tools::intern_error("m_aTrainShape.m_eTrainType not set");
    }
}
}
