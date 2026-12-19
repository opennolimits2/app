#include "nolimits/main_window.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_state.hpp"
#include "engine/terminate_program_exception.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_button.hpp"
#include "nolimits/main_intern.hpp"

#include <cstdint>
#include <list>
#include <string>

namespace nolimits {
namespace {
constexpr auto main_window_style = engine::gui::WindowStyle::custom_background | engine::gui::WindowStyle::always_active;
}

MainWindow::MainWindow() {
    apply_current_skin();
}

void MainWindow::load(engine::JobState& job, Main* owner) {
    {
        engine::FilePath const path("base:data/gui/main/mainnew.xml");
        if (!Dialog::load(job, path, false)) {
            std::string message = "Cannot load dialog file: ";
            message.append(path.text.data(), path.text.size());
            throw engine::TerminateProgramException(message);
        }
    }
    main = owner;
    auto combined_style = style | main_window_style;
    set_style(&combined_style);
}

void MainWindow::apply_skin(engine::gui::Skin* applied) {
    engine::gui::GUIObject::apply_skin(applied);
    background_color = 0;
}

namespace {
enum class MainWindowKey {
    right = 131,
    left = 132,
    down = 133,
    up = 134,
};
}

bool MainWindow::handle_pressed(engine::gui::GUIObject* source) {
    if (main == nullptr) {
        return false;
    }
    if (source->has_identifier("nl2.main.quit")) {
        request_application_quit();
        return true;
    }
    if (source->has_identifier("nl2.main.info")) {
        main->show_info_window();
        return true;
    }
    if (source->has_identifier("nl2.main.setup")) {
        main->show_setup();
        return true;
    }
    if (source->has_identifier("nl2.main.edit")) {
        main->enter_editor();
        return true;
    }
    if (source->has_identifier("nl2.main.play")) {
        main->browse_parks();
        return true;
    }
    if (source->has_identifier("nl2.main.help")) {
        main->open_help();
        return true;
    }
    if (source->has_identifier("nl2.main.close")) {
        main->close_park_from_menu();
        return true;
    }
    return false;
}

bool MainWindow::key_event(std::int32_t key, std::int32_t, std::int32_t down) {
    switch (static_cast<MainWindowKey>(key)) {
    case MainWindowKey::right:
    case MainWindowKey::down:
        if (down) {
            engine::gui::GuiState::instance()->focus_next_view(this, false);
        }
        return true;
    case MainWindowKey::left:
    case MainWindowKey::up:
        if (down) {
            engine::gui::GuiState::instance()->focus_previous_view(this, false);
        }
        return true;
    }
    return false;
}
}
