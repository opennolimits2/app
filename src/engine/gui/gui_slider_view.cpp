#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/xml.hpp"

namespace engine::gui {

IntrusivePointer<SliderView> create_slider_view() {
    return IntrusivePointer<SliderView>{new SliderView()};
}

bool load_slider_view_attributes(JobState&, FilePath const&, XMLTagElement* element, SliderView* view) {
    auto vertical = false;
    if (element->get_bool_attribute("vertical", vertical)) {
        view->set_vertical(vertical);
    }
    auto integer_mode = false;
    if (element->get_bool_attribute("intmode", integer_mode)) {
        view->set_integer_values(integer_mode);
    }
    auto left = 0.0;
    auto right = 1.0;
    auto const has_left = element->get_double_attribute("leftrangevalue", left);
    auto const has_right = element->get_double_attribute("rightrangevalue", right);
    if (has_right || has_left) {
        view->set_range(left, right);
    }
    return true;
}

}
