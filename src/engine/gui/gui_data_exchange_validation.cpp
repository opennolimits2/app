#include "engine/gui/gui_data_exchange.hpp"

#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"

#include <string>

namespace engine::gui {

IntrusivePointer<View> find_view_to_validate(DataExchange* exchange, char const* name) {
    if (!exchange->validates_view(name)) {
        return {};
    }
    return exchange->window->find_view(name);
}

void validate_sign_effect(DataExchange* exchange, char const* name, bool allows_zero) {
    if (allows_zero) {
        exchange->validate_with_callback(
            name,
            [](void*, View* view, std::string* message) {
                if (view == nullptr) {
                    return true;
                }
                if (view->numeric_value() < 0.0) {
                    message->assign("Value must be >= 0");
                    return false;
                }
                return true;
            },
            nullptr);
        return;
    }
    exchange->validate_with_callback(
        name,
        [](void*, View* view, std::string* message) {
            if (view == nullptr) {
                return true;
            }
            if (view->numeric_value() <= 0.0) {
                message->assign("Value must be > 0");
                return false;
            }
            return true;
        },
        nullptr);
}

}
