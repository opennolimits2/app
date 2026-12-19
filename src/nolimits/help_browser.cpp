#include "nolimits/help_browser.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/html_view.hpp"
#include "engine/gui/internal_browser.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/html_document.hpp"
#include "engine/htmlbrowser/h_browser.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "nolimits/editor_window_helpers.hpp"
#include "nolimits/help_search.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_intern.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/search_hit_count_less.hpp"
#include "nolimits/startup_parameters.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

std::unique_ptr<HelpBrowser>& HelpBrowser::instance_owner() {
    static std::unique_ptr<HelpBrowser> browser;
    return browser;
}

HelpBrowser* HelpBrowser::instance() {
    return instance_owner().get();
}
namespace {
constexpr std::int32_t close_key_command = 1;

}

HelpBrowser::HelpBrowser() {
    engine::IntrusivePointer<engine::RefObject> const object_callback{
        new engine::gui::ObjectEventCallbackMemberImpl<HelpBrowser>(this, &HelpBrowser::object_event)};
    engine::IntrusivePointer<engine::RefObject> const window_callback{new engine::gui::WindowEventCallbackImpl<HelpBrowser>(this, &HelpBrowser::window_event)};
    {
        engine::FilePath const path("base:data/gui/helpwindow.xml");
        window.reset(engine::gui::load_window_file(path, object_callback.get(), window_callback.get()).release_ownership());
    }
    if (window != nullptr) {
        window->set_input_filter(true);
        window->set_reachable_under_modal(true);
        window->set_focuses_default_view(false);
        if (head_mounted_mode()) {
            window->set_view_visible("externalbrowser.button", false);
        }
        auto html_view = window->find_html_view("help.html");
        if (html_view.get() != nullptr) {
            html_view->browser->browser.add_listener(this);
        }
        if (auto search_field = window->find_text_field_view("search.textfield"); search_field != nullptr) {
            search_field->set_shows_search_icon(true);
            search_field->set_keeps_value_on_focus_loss(true);
        }
        struct IconButton {
            char const* identifier;
            char const* icon_path;
        };
        constexpr std::array<IconButton, 3> icon_buttons = {{
            {.identifier = "back.button", .icon_path = "base:data/icons/back.png"},
            {.identifier = "forward.button", .icon_path = "base:data/icons/forward.png"},
            {.identifier = "home.button", .icon_path = "base:data/icons/home.png"},
        }};
        for (auto const& icon_button : icon_buttons) {
            auto button = window->find_button_view(icon_button.identifier);
            if (button == nullptr) {
                continue;
            }
            button->icons.set_dark_skin_adjustment(1.0f, -0.8f, 0.8f, true);
            button->set_button_view_icon(engine::FilePath(icon_button.icon_path));
            button->set_text("");
        }
    }
}

HelpBrowser::~HelpBrowser() {
    if (window != nullptr) {
        auto html_view = window->find_html_view("help.html");
        if (html_view.get() != nullptr) {
            html_view->browser->browser.remove_listener(this);
        }
        if (window->is_open()) {
            window->hide();
        }
    }
}

bool HelpBrowser::is_shown() const {
    return window != nullptr && window->shown && !window->fading_out;
}

void HelpBrowser::close() {
    if (window == nullptr || !window->is_open()) {
        return;
    }
    window->hide();
}

void close_help_window() {
    auto* const browser = HelpBrowser::instance();
    if (browser == nullptr || !browser->is_shown()) {
        return;
    }
    browser->close();
}

bool help_window_visible() {
    auto* const browser = HelpBrowser::instance();
    return browser != nullptr && browser->is_shown();
}

void HelpBrowser::open(char const* path) {
    if (window == nullptr) {
        return;
    }
    auto html_view = window->find_html_view("help.html");
    if (html_view.get() != nullptr) {
        html_view->browser->browser.open(path);
    }
    if (!window->is_open()) {
        closed = false;
    }
    window->show();
}

void HelpBrowser::go_back() {
    if (window == nullptr) {
        return;
    }
    auto html_view = window->find_html_view("help.html");
    if (html_view.get() != nullptr) {
        html_view->browser->browser.back();
    }
}

void HelpBrowser::go_forward() {
    if (window == nullptr) {
        return;
    }
    auto html_view = window->find_html_view("help.html");
    if (html_view.get() != nullptr) {
        html_view->browser->browser.forward();
    }
}

void HelpBrowser::show_page(engine::FilePath const& base_path, std::string const& html) {
    if (window == nullptr) {
        return;
    }
    auto html_view = window->find_html_view("help.html");
    if (html_view.get() != nullptr) {
        engine::FilePath path;
        path.assign_text(base_path.text.c_str());
        html_view->browser->browser.open_html(path, html);
    }
    if (!window->is_open()) {
        closed = false;
        window->show();
    }
}

void HelpBrowser::document_changed(engine::htmlbrowser::HBrowser* source) {
    if (window == nullptr) {
        return;
    }
    auto back_button = window->find_button_view("back.button");
    if (back_button.get() != nullptr) {
        back_button->set_enabled(source->history_index > 0);
    }
    auto forward_button = window->find_button_view("forward.button");
    if (forward_button.get() != nullptr) {
        forward_button->set_enabled(source->history_count > source->history_index + 1);
    }
}

bool HelpBrowser::object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto const type = static_cast<engine::gui::ViewEvent>(data->type);
    if (type == engine::gui::ViewEvent::edit_committed) {
        if (!source->has_identifier("search.textfield")) {
            return false;
        }
        if (closed) {
            return false;
        }
        search();
        return true;
    }
    if (type != engine::gui::ViewEvent::pressed) {
        return false;
    }
    if (source->has_identifier("home.button")) {
        engine::FilePath path;
        assign_help_directory(path);
        path.append_component("index.html");
        open(path.text.c_str());
        return true;
    }
    if (source->has_identifier("back.button")) {
        go_back();
        return true;
    }
    if (source->has_identifier("forward.button")) {
        go_forward();
        return true;
    }
    if (!source->has_identifier("externalbrowser.button")) {
        return false;
    }
    if (head_mounted_mode()) {
        return false;
    }
    engine::FilePath path;
    assign_help_directory(path);
    path.append_component("index.html");
    std::string url;
    url.append("file://");
    url.append(path.text);
    engine::gui::open_url(url.c_str());
    return true;
}

bool HelpBrowser::window_event(engine::gui::Window*, engine::gui::WindowEvent type, std::int32_t argument, engine::gui::Variant const*,
                                 engine::gui::Variant const* second) {
    if (type == engine::gui::WindowEvent::input) {
        if (static_cast<engine::gui::EventType>(argument) != engine::gui::EventType::key) {
            return false;
        }
        ASSERT(std::holds_alternative<void const*>(*second));
        auto const* const event = static_cast<engine::gui::KeyInput const*>(std::get<void const*>(*second));
        if (event->key != engine::KeyCode::f1 || event->action != close_key_command) {
            return false;
        }
        if (window != nullptr && window->is_open()) {
            window->hide();
        }
        return true;
    }
    if (type != engine::gui::WindowEvent::close_requested) {
        return false;
    }
    closed = true;
    return false;
}

void HelpBrowser::assign_help_directory(engine::FilePath& path) {
    if (!startup_parameters().help_directory.text.empty()) {
        path.assign(startup_parameters().help_directory);
        return;
    }
    path.assign(engine::application_directory());
    path.append_component("help");
}

void HelpBrowser::open_page(char const* page) {
    if (!engine::FilePath::is_valid_text(page) || page[0] == '/') {
        return;
    }
    auto& viewer = instance_owner();
    if (viewer == nullptr) {
        viewer = std::make_unique<HelpBrowser>();
    }
    engine::FilePath path;
    assign_help_directory(path);
    path.append_component(page);
    viewer->open(path.text.c_str());
}

namespace {
constexpr std::int32_t HIT_TEXT_CAPACITY = 100;

struct WaitCursorGuard {
    bool active;

    ~WaitCursorGuard() {
        if (active) {
            engine::gui::SystemCursor::pop_wait();
        }
    }
};
}

void HelpBrowser::scan_file(engine::FilePath const& path, SearchIndex& index) {
    auto file = engine::open_file(path);
    if (file == nullptr) {
        return;
    }
    engine::HTMLDocument document;
    {
        auto const error = document.load(file.get());
    }
    engine::IntrusivePointer<HelpBrowser::SearchItem> const item{new HelpBrowser::SearchItem};
    document.find_title(item->title);
    item->path = path.text;
    auto const page = index.add_item(item.get());
    if (auto* const body = document.find_body(); body != nullptr) {
        add_element_words(static_cast<engine::HTMLTagElement*>(body), page, index);
    }
}

void HelpBrowser::search() {
    if (window == nullptr) {
        return;
    }
    auto field = window->find_text_field_view("search.textfield");
    if (field.get() == nullptr) {
        return;
    }
    if (field->has_focus()) {
        engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
    }
    std::string text = field->string_value();
    engine::trim(text);
    if (text.empty()) {
        return;
    }
    std::vector<std::string> words;
    tokenize_search_text(text.c_str(), words);
    if (words.empty()) {
        return;
    }
    WaitCursorGuard const wait_cursor{.active = engine::gui::is_initialized()};
    if (wait_cursor.active) {
        engine::gui::SystemCursor::push_wait();
    }
    std::vector<engine::FilePath> files;
    engine::FilePath help_directory;
    assign_help_directory(help_directory);
    engine::FilePath excluded = help_directory;
    excluded.append_component("test");
    list_help_files(help_directory, excluded, files);
    SearchIndex index;
    for (auto const& file : files) {
        scan_file(file, index);
    }
    std::vector<SearchHit> hits;
    index.find_all(words, hits);
    std::sort(hits.begin(), hits.end(), SearchHitCountLess{});
    std::string html;
    std::string escaped;
    std::string file_name;
    html.append("<html>\n");
    html.append("<head>\n");
    html.append("</head>\n");
    html.append("<body background=\"graphics/background2.png\">\n");
    html.append("  <h2>Search Results for '");
    engine::escape_html_text(text.c_str(), escaped, false);
    html.append(escaped.data(), escaped.size());
    html.append("'</h2>\n");
    html.append("  <p>\n");
    if (hits.empty()) {
        html.append("  Not Found\n");
    }
    for (auto position = hits.size(); position != 0; --position) {
        auto const& hit = hits[position - 1];
        engine::IntrusivePointer<engine::RefObject> object;
        HelpBrowser::SearchItem* volatile item = nullptr;
        if (hit.page != 0 && hit.page <= index.items.size()) {
            object = index.items[hit.page - 1];
        }
        if (object != nullptr) {
            item = dynamic_cast<HelpBrowser::SearchItem*>(object.get());
        }
        engine::escape_html_text(item->path.c_str(), escaped, false);
        html.append("  <a href=\"");
        html.append(escaped.data(), escaped.size());
        html.append("\">");
        if (!item->title.empty()) {
            engine::escape_html_text(item->title.c_str(), escaped, false);
        } else {
            engine::FilePath item_path;
            item_path.text = item->path;
            item_path.get_file_name(file_name);
            engine::escape_html_text(file_name.c_str(), escaped, false);
        }
        html.append(escaped.data(), escaped.size());
        html.append("</a>");
        char buffer[HIT_TEXT_CAPACITY];
        std::snprintf(buffer, sizeof(buffer), " (%d hit%s)", static_cast<std::int32_t>(hit.count), hit.count > 1 ? "s" : "");
        html.append(buffer);
        html.append("<br>\n");
    }
    html.append("  </p>\n");
    html.append("</body>\n");
    html.append("</html>\n");
    show_page(help_directory, html);
}

void HelpBrowser::recreate_window() {
    auto* const browser = instance();
    if (browser == nullptr) {
        return;
    }
    if (browser->is_shown()) {
        browser->close();
    }
    instance_owner().reset();
}
}
