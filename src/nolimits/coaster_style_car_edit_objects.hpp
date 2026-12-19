#pragma once

#include "nolimits/coaster_style.hpp"

#include <cstdint>

namespace nolimits {

struct EditObjectMatrixStack;
struct Car;

void add_zierer_tower_car_edit_objects(CoasterStyle const* style, EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count);
void add_band_m_hyper_car_edit_objects(CoasterStyle const* style, EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count);
void add_intamin_hyper_car_edit_objects(CoasterStyle const* style, EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count);
void add_schwarzkopf_classic_looping_car_edit_objects(CoasterStyle const* style, EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count);
void add_vekoma_minetrain_car_edit_objects(CoasterStyle const* style, EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count);
void add_vekoma_mk711_car_edit_objects(CoasterStyle const* style, EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count);

}
