#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct InfoDialogLine {
    engine::IntrusivePointer<engine::gui::LabelView> label;
    std::int32_t offset = 0;
};

struct InfoDialogText {
    std::string text;
    std::string link;
    engine::gui::LinkCallback callback = nullptr;
};

struct InfoDialog : engine::gui::Dialog {
    InfoDialog();

    void apply_skin(engine::gui::Skin* applied) override;
    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;

    std::vector<InfoDialogLine> fixed_lines;
    std::uint32_t link_color = 0;

    void rebuild_text();

private:
    void tint_links();
    static bool open_linked_help_page(engine::gui::LabelView* label, std::string const& page);
};
}
