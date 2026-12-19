#include "nolimits/vekoma_mk711_base_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_slot_modules.hpp"

#include <cstdint>

namespace nolimits {
SlotModuleLists VekomaMK711BaseCoasterStyle::load_car_modules(engine::JobState*, OptionNames const* options, std::int32_t car_index,
                                                                std::int32_t car_count) const {
    SlotModuleLists lists;
    if (car_index == 0) {
        return lists;
    }
    auto no_back_cover = options->has_option("nobackcover");
    auto no_body = options->has_option("nobody");
    auto const no_skirt = options->has_option("noskirt");
    if (car_index == 1) {
        auto const no_body_front_car = options->has_option("nobodyfrontcar");
        no_body = no_body_front_car | no_body;
    }
    if (car_count - 1 == car_index) {
        auto const no_back_cover_rear_car = options->has_option("nobackcoverrearcar");
        no_back_cover = no_back_cover_rear_car | no_back_cover;
    }
    lists.emplace_module(engine::FilePath("car_common"));
    if (style_id == CoasterStyleId::vekoma_mk711_launch) {
        lists.emplace_module(engine::FilePath("fin_launch"));
    } else {
        lists.emplace_module(engine::FilePath("fin_normal"));
    }
    if (!no_body) {
        lists.emplace_module(engine::FilePath("car"));
        if (!no_back_cover) {
            lists.emplace_module(engine::FilePath("car_backcover"));
        }
    }
    if (!no_skirt) {
        lists.emplace_module(engine::FilePath("car_skirts"));
    }
    return lists;
}

SlotModuleLists VekomaMK711BaseCoasterStyle::load_gear_modules(engine::JobState*, OptionNames const* options, std::int32_t gear_index,
                                                                 std::int32_t) const {
    SlotModuleLists lists;
    auto const remainder = gear_index % 2;
    if (remainder != 0 && remainder != 1) {
        return lists;
    }
    lists.emplace_module(engine::FilePath("bogie_common"));
    if (!options->has_option("noshield")) {
        lists.emplace_module(engine::FilePath("bogie_shield"));
    }
    if (remainder == 1) {
        lists.emplace_module(engine::FilePath("bogie_rearpart"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("bogie_frontpart"));
    return lists;
}

void VekomaMK711BaseCoasterStyle::complete_loading() {
    options.push_back({.name = "nobodyfrontcar", .caption ="No Body Front Car"});
    options.push_back({.name = "nobackcoverrearcar", .caption ="No Back Cover Rear Car"});
    options.push_back({.name = "nobackcover", .caption ="No Back Cover (All Cars)"});
    options.push_back({.name = "nobody", .caption ="No Body (All Cars)"});
    options.push_back({.name = "noskirt", .caption ="No Skirt"});
    options.push_back({.name = "noshield", .caption ="No Wheel Shield"});
}

bool VekomaMK711BaseCoasterStyle::apply_default_colors(CoasterStyleSettings* settings) const {
    CoasterStyle::apply_default_colors(settings);
    settings->chassis_color = 0xff49473f;
    settings->car_color = 0xff4b6a9d;
    settings->seat_color = 0xff1e2536;
    settings->harness_color = 0xff7e7e7e;
    settings->gear_color = 0xff232323;
    return true;
}
}
