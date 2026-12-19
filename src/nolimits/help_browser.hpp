#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/htmlbrowser/h_browser_listener.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace engine::htmlbrowser {
struct HBrowser;
}

namespace engine::gui {
struct GUIObject;
}

namespace nolimits {
struct SearchIndex;

struct HelpBrowser : engine::htmlbrowser::HBrowserListener {
    struct SearchItem : engine::RefObject {
        std::string path;
        std::string title;
    };

    engine::IntrusivePointer<engine::gui::Window> window;
    bool closed = false;

    static std::unique_ptr<HelpBrowser>& instance_owner();
    static HelpBrowser* instance();
    static void open_page(char const* page);
    static void recreate_window();
    static void assign_help_directory(engine::FilePath& path);
    static void scan_file(engine::FilePath const& path, SearchIndex& index);

    HelpBrowser();
    ~HelpBrowser() override;
    void open(char const* path);
    bool is_shown() const;
    void close();
    void go_back();
    void go_forward();
    void show_page(engine::FilePath const& base_path, std::string const& html);
    void search();
    void document_changed(engine::htmlbrowser::HBrowser* source) override;
    bool object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool window_event(engine::gui::Window* source, engine::gui::WindowEvent type, std::int32_t argument, engine::gui::Variant const* first,
                      engine::gui::Variant const* second);
};
}
