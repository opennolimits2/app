#pragma once

#include "engine/console_front_end.hpp"
#include "engine/gui/gui_console_front_end.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
struct GuiConsoleWindow;
struct Skin;

struct GuiConsoleWindow : Dialog {
    GuiConsoleWindow();
    ~GuiConsoleWindow() override;

    void apply_skin(Skin* applied) override;
    bool handle_pressed(GUIObject* source) override;
    void update(std::int32_t time) override;

    IntrusivePointer<GuiConsoleFrontEnd> front_end;
    bool output_changed = true;
    std::uint8_t alert_flags = 0;

    void console_changed(Console* console);
};
}
