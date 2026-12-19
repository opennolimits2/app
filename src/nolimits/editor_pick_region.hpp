#pragma once

#include "engine/frustum_query.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/pick_object.hpp"

#include <cstdint>

namespace nolimits {

struct EditView;

engine::IntrusivePointer<PickObject> pick_object_under_cursor(EditView* edit_view, engine::gui::Point const* point, std::int64_t* index, double* distance,
                                                          engine::Vector3<float>* position);

}
