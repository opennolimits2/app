#include "nolimits/virtual_reality_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/tab_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/renderer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/setup_dialog.hpp"

#include <cstdint>
#include <memory>
#include <new>

namespace nolimits {

namespace {

}

VirtualRealityDialog::VirtualRealityDialog() {
    {
        engine::FilePath const path("base:data/gui/main/setupwindow.xml");
        load_path(path, true);
    }
    SetupDialog::configure_vr_comfort_controls(this);
}

VirtualRealityDialog::~VirtualRealityDialog() = default;

void VirtualRealityDialog::update_controls() {
    auto& window = *this;
    Dialog::update_controls();
    window.set_view_visible("vrinternwarning.label", false);
    auto tab = window.find_tab_view("tab");
    auto border = window.find_view("vr_intern_prefsize_test.border");
    auto virtual_reality_tab = window.find_view("vr.tab");
    if (tab.get() != nullptr && border.get() != nullptr && virtual_reality_tab.get() != nullptr) {
        for (auto index = static_cast<std::int32_t>(tab->child_views.size()) - 1; index >= 0; --index) {
            auto const child = tab->child_view_at(index);
            if (child.get() != virtual_reality_tab.get()) {
                tab->remove_child_view(child.get());
            }
        }
        auto rect = window.content_rect;
        auto const border_width = border->rect.width;
        auto const border_height = border->rect.height;
        auto const tab_width = virtual_reality_tab->rect.width;
        auto const tab_height = virtual_reality_tab->rect.height;
        auto changes_size = true;
        if (border_width != 0) {
            rect.width = (border_width - tab_width) + rect.width;
            if (border_height != 0) {
                rect.height = (border_height - tab_height) + rect.height;
            }
        } else if (border_height != 0) {
            rect.height = (border_height - tab_height) + rect.height;
        } else {
            changes_size = false;
        }
        if (changes_size) {
            engine::gui::Point const position = {.x = rect.x, .y = rect.y};
            window.set_content_rect(&position, rect.width, rect.height);
        }
    }
    window.set_view_visible("vr_intern_warning.label", false);
    window.set_view_visible("vr_intern_prefsize_test.border", false);
    auto* const display = engine::head_mounted_display();
    auto hud_visible = false;
    if (display != nullptr && display->present()) {
        hud_visible = developer_mode();
    }
    window.set_view_visible("vr_copy_to_screen.checkbox", false);
    window.set_view_visible("vr_perf_hud.checkbox", hud_visible);
}

void VirtualRealityDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange_vr_comfort_settings(exchange, &settings);
}

void VirtualRealityDialog::help_requested() {
    HelpBrowser::open_page("pages/setup.html#virtualrealitytab");
}

bool VirtualRealityDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (!source->has_identifier("vr_perf_hud.checkbox")) {
        return false;
    }
    if (auto* const display = engine::head_mounted_display(); display != nullptr) {
        display->set_performance_hud(data->argument != 0);
    }
    return true;
}

void show_virtual_reality_settings() {
    auto* const current = mutable_settings();
    if (current == nullptr) {
        return;
    }
    engine::IntrusivePointer<VirtualRealityDialog> const dialog(new VirtualRealityDialog());
    dialog->settings.assign(*current);
    if (dialog->run_modal() == engine::gui::DialogResult::accepted) {
        current->assign(dialog->settings);
        if (Main::instance() != nullptr) {
            apply_virtual_reality_vignette();
        }
    }
}

}
