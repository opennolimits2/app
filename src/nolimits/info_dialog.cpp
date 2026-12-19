#include "nolimits/info_dialog.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/joined_text.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/main_application.hpp"
#include "engine/material_shader.hpp"
#include "nolimits/revision.hpp"
#include "nolimits/version.hpp"
#include "engine/file_path.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr auto CONTRIBUTORS_COPYRIGHT_TEXT = joined_text("Copyright \xc2\xa9 2026-present ", application_name, " contributors");

constexpr std::uint32_t DEFAULT_LINK_COLOR = 0xff000000;

using engine::gui::GUIObject;
using engine::gui::LabelView;
using engine::gui::Rect;
using engine::gui::View;
using engine::gui::Window;

}

bool InfoDialog::open_linked_help_page(LabelView*, std::string const& page) {
    HelpBrowser::open_page(page.c_str());
    return true;
}

InfoDialog::InfoDialog() {
    {
        engine::FilePath const path("base:data/gui/main/infowindow.xml");
        load_path(path, false);
    }
    set_reachable_under_modal(true);
    apply_current_skin();
    rebuild_text();
}

void InfoDialog::rebuild_text() {
    std::string build_text;
    build_text.assign(version_text);
    build_text.append(" Rev ");
    build_text.append(revision_text);
    build_text.append(", ");
    build_text.append(platform_name);
    std::vector<InfoDialogText> const fixed_texts = {
        {.text = application_name},
        {.text = build_text},
        {.text = "Copyright \xc2\xa9 2014-2026 Ole Lange"},
        {.text = CONTRIBUTORS_COPYRIGHT_TEXT.data()},
        {.text = ""},
        {.text = "What's new", .link = "pages/news.html", .callback = &open_linked_help_page},
        {.text = "Credits", .link = "pages/credits.html", .callback = &open_linked_help_page},
        {.text = "Licenses", .link = "pages/licenses.html", .callback = &open_linked_help_page},
    };
    fixed_lines.clear();
    auto line_offset = std::int32_t{0};
    auto line_height = std::int32_t{0};
    for (auto const& entry : fixed_texts) {
        if (!entry.text.empty()) {
            auto label = engine::gui::create_label_view_with_string(entry.text);
            if (!entry.link.empty() && entry.callback != nullptr) {
                label->set_link(entry.link, entry.callback);
            }
            fixed_lines.push_back({.label = engine::IntrusivePointer<LabelView>::retained(label.get()), .offset = line_offset});
            auto* const label_font = label->font.get();
            line_height = label_font != nullptr ? static_cast<std::int32_t>(std::ceil(label_font->height())) : 0;
            auto const text_width = label->text_width();
            auto const text_height = label->text_height();
            Rect const area = {.x = 0, .y = line_offset, .width = text_width, .height = text_height};
            label->set_rect(&area);
        }
        line_offset += line_height;
    }
    if (auto const fixed_view = find_view("fixed.view"); fixed_view.get() != nullptr) {
        auto& view = *fixed_view.get();
        while (view.child_views.size() != 0) {
            auto const child = view.child_view_at(0);
            view.remove_child_view(child.get());
        }
        for (auto const& line : fixed_lines) {
            auto const child = engine::IntrusivePointer<View>::retained(static_cast<View*>(line.label.get()));
            view.add_child_view(&child);
        }
    }
    tint_links();
}

void InfoDialog::tint_links() {
    for (auto const& line : fixed_lines) {
        auto* label = line.label.get();
        if (label == nullptr || label->link.empty()) {
            continue;
        }
        label->set_foreground_color(link_color);
        label->invalidate_area(nullptr);
    }
}

void InfoDialog::apply_skin(engine::gui::Skin* applied) {
    GUIObject::apply_skin(applied);
    link_color = DEFAULT_LINK_COLOR;
    engine::gui::find_skin_color(applied, "urlTextColor", &link_color);
    tint_links();
}

bool InfoDialog::handle_object_event(GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    if (source->has_identifier("gui.ok")) {
        hide();
        return true;
    }
    if (source->has_identifier("console.button")) {
        show_status_window();
        return true;
    }
    return false;
}

}
