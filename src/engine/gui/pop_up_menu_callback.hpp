#pragma once

namespace engine::gui {
struct MenuItem;

struct PopUpMenuCallback {
    virtual ~PopUpMenuCallback() = default;
    virtual void remember_activated_item(MenuItem* item) = 0;
    virtual void open_previous_menu() = 0;
    virtual void open_next_menu() = 0;
};
}
