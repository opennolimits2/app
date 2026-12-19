#pragma once

#include "engine/gui/directory_listing.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/file_dialog_flag.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/gui/file_filter.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/multi_browser_list_entry.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct JobState;
struct XMLTagElement;
struct XMLTagIterator;
}

namespace engine::gui {
struct AbstractPreviewImageManager;
struct BitmapPreviewLoader;
struct GUIObject;
struct Graphics;
}

namespace nolimits {
struct MultiBrowserEntryDescription {
    std::string name;
    engine::FilePath path;
    std::string tooltip;
    std::string tags;
    float score = 0.0f;
    bool is_folder = false;
    bool hidden = false;
    bool write_protected = false;
    bool user_entry = false;
    bool update_pending = false;
};

bool file_path_less(engine::FilePath const& left, engine::FilePath const& right);

struct MultiBrowserDialog;

struct MultiBrowserCategory {
    virtual ~MultiBrowserCategory() = default;

    MultiBrowserDialog* dialog = nullptr;
    std::int32_t selection_priority = 0;
    std::int32_t type = 0;

    virtual char const* name_text() = 0;
    virtual void refresh(bool reset) = 0;
    virtual bool can_create_group();
    virtual bool create_group();
    virtual char const* create_group_label();
    virtual bool can_go_up();
    virtual bool go_up();
    virtual bool can_remove();
    virtual bool can_add_to_favorites();
    virtual bool can_rate();
    virtual bool can_redownload();
    virtual bool remove_entries(std::vector<std::int32_t> const& indices);
    virtual bool rate_entry(std::int32_t index);
    virtual bool redownload_entry(std::int32_t index);
    virtual char const* remove_label(bool for_menu);
    virtual char const* remove_tooltip();
    virtual bool can_add_entry();
    virtual char const* add_entry_label();
    virtual std::int32_t add_entry(engine::FilePath const& path);
    virtual std::int32_t entry_count() = 0;
    virtual void get_entry(std::int32_t index, MultiBrowserEntryDescription& description) = 0;
    virtual void open_entry(std::int32_t index) = 0;
    virtual void set_path(engine::FilePath const& path) = 0;
    virtual bool can_open_path(engine::FilePath const& path) = 0;
    virtual std::string current_path_text() = 0;
    virtual void reset_path();
    virtual bool has_entry_filter();
    virtual bool matches_entry_filter(engine::FilePath const& path, void const* file_filter);
    virtual char const* path_prefix();
    virtual bool set_location(engine::FilePath const& location);
    virtual engine::FilePath location();
    virtual engine::IntrusivePointer<engine::RefObject> start_search();
    virtual void search(engine::RefObject* scan, std::vector<MultiBrowserEntryDescription>& results, std::vector<std::string> const& query_words,
                        engine::gui::FileFilter const* file_filter);
    bool entry_out_of_range(std::int32_t index);
    bool has_file_system_type() const;
};

char const* bitmap_file_filter(bool portable_only);
char const* terrain_water_file_filter();
char const* terrain_layer_file_filter();
char const* terrain_layers_file_filter();
char const* environment_file_filter();
char const* script_file_filter();
char const* video_file_filter();

struct MultiBrowserLocation {
    engine::FilePath path;
    std::string search_query;
    std::int32_t category_index = -1;
};

enum class MultiBrowserSearchScope : std::uint8_t {
    current_and_related,
    current_only,
    all_categories,
};

struct MultiBrowserSearchResultsCategory;
struct MultiBrowserRecentOrFavoritesCategory;

struct MultiBrowserDialog : engine::gui::Dialog {
    explicit MultiBrowserDialog(engine::FilePath const& settings_file);
    ~MultiBrowserDialog() override;

    void apply_skin_style(engine::gui::Skin* skin, engine::gui::SkinClass* skin_class, engine::gui::SkinStyle const* style) override;
    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void help_requested() override;
    bool handle_window_event(engine::gui::Window* source, engine::gui::WindowEvent type, std::int32_t argument, engine::gui::Variant const* first,
                             engine::gui::Variant const* second) override;
    void update(std::int32_t time) override;
    void update_controls() override;

    std::vector<std::unique_ptr<MultiBrowserCategory>> categories;
    engine::IntrusivePointer<engine::RefObject> preview_loader;
    engine::IntrusivePointer<engine::gui::AbstractPreviewImageManager> preview_image_manager;
    engine::IntrusivePointer<engine::RefObject> icon_loader;
    std::string file_filter_text;
    std::string default_path_identifier;
    engine::IntrusivePointer<engine::RefObject> cached_folder_icon;
    engine::IntrusivePointer<engine::RefObject> cached_category_icon;
    engine::IntrusivePointer<engine::RefObject> cached_file_icon;
    MultiBrowserCategory* current_category = nullptr;
    std::vector<engine::gui::FileFilter> file_filters;
    std::map<std::string, std::string> category_paths;
    std::vector<engine::FilePath> selected_paths;
    engine::FilePath settings_path;
    std::unique_ptr<MultiBrowserRecentOrFavoritesCategory> detached_recent_category;
    std::unique_ptr<MultiBrowserRecentOrFavoritesCategory> detached_favorites_category;
    engine::IntrusivePointer<engine::gui::Window> child_window;
    std::vector<MultiBrowserLocation> history;
    std::int32_t history_index = -1;
    std::int32_t next_change_check_time = 0;
    bool navigating_history = false;
    std::int32_t selected_file_filter = -1;
    std::int32_t scaled_spacing = 0;
    float preview_size_fraction = 0.0f;
    std::int32_t preview_size = 0;
    std::int32_t selected_category_setting = -1;
    bool hide_extension = true;
    bool show_details = false;
    bool show_file_path_field = false;
    bool multiple_selection = false;
    bool shows_protocol_paths = true;
    bool modified = false;
    bool shows_recent_folders = false;
    std::unique_ptr<MultiBrowserSearchResultsCategory> search_results;
    std::int32_t search_origin_category_index = -1;
    MultiBrowserSearchScope search_scope = MultiBrowserSearchScope::current_and_related;
    bool keeps_search_text = false;
    bool close_requested = false;

    std::int32_t current_category_index() const;
    std::int32_t category_index_of_type(std::int32_t category_type) const;
    MultiBrowserCategory* category_at(std::int32_t index) const;
    void clear_modified();
    std::int32_t preview_size_for(float fraction, bool scaled) const;
    void load_settings(engine::JobState& job_state);
    bool category_path_setting(MultiBrowserCategory* category, std::string& key, std::string& relative_path) const;
    bool is_modified() const;
    MultiBrowserRecentOrFavoritesCategory* recent_category() const;
    MultiBrowserRecentOrFavoritesCategory* favorites_category() const;
    bool add_favorite(engine::FilePath const& path, bool is_folder);
    void remove_favorite(engine::FilePath const& path);
    void append_recent_path(engine::FilePath const& path);
    void add_recent_path(engine::FilePath const& path);
    void remove_recent(engine::FilePath const& path);
    void clear_recent_paths();
    std::int32_t recent_path_count() const;
    void get_recent_path(std::int32_t index, engine::FilePath& path) const;
    bool file_filters_match(engine::FilePath const& path) const;
    void save_settings(engine::JobState& job, bool only_when_modified);
    void set_file_filters(char const* file_filter);
    void setup(char const* title, char const* file_filter, char const* browser_identifier, engine::RefObject* loader);
    std::int32_t add_category(std::unique_ptr<MultiBrowserCategory> owned, std::int32_t priority, bool select);
    void add_file_system_category(std::int32_t priority, bool select, char const* name, engine::FilePath const& root, std::int32_t category_type);
    void add_recent_category(std::int32_t priority, bool select);
    void add_favorites_category(std::int32_t priority, bool select);
    std::int32_t add_library_category(MultiBrowserLibrary* library, char const* path, std::int32_t priority, bool select);
    void select_category_index(std::int32_t index);
    void select_default_category();
    void select_category(std::int32_t index);
    void select_remembered_category();
    void refresh_entries();
    void update_control_states();
    bool load(engine::JobState& job);
    void apply_list_view_styles();
    void clear_previews();
    void remove_category(std::int32_t index);
    void reload_current_category();
    std::int32_t first_visible_entry_index();
    void scroll_entry_visible(std::int32_t index);
    void set_shows_protocol_paths(bool shows);
    void go_up();
    void go_back();
    void go_forward();
    void record_location();
    void apply_location(MultiBrowserLocation const& location);
    void update_details_layout();
    void update_path_field_layout();
    void show_add_menu();
    void open_typed_path();
    void run_search(std::string const& query);
    void search_from_field();
    void show_search_scope_menu();
    void open_folder_in_file_system(engine::FilePath const& folder);
    void reload_changed_directory(std::int32_t time);
    void layout_category_list();
    void select_library_path(char const* path);
    void collect_selected_paths();
    void remove_selected_entries();
    void add_selected_entry_to_favorites();
    void show_selected_entry_info();
    engine::gui::Window* info_window();
    void add_entry_with_file_chooser();
    void apply_selected_paths_to_list();
    void select_entry_for_selected_path();
    void activate_entry(std::int32_t index);
    void paint_entry_link_arrow(engine::gui::Graphics* graphics, engine::gui::ListItem const& item);
    void show_entry_menu();
    bool handle_info_window_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    void set_preview_size_fraction(float fraction);
    void set_preview_enabled(bool enabled);
    engine::gui::DialogResult run(std::vector<engine::FilePath>* selected, bool multiple);
    engine::IntrusivePointer<MultiBrowserListEntry> list_entry_at(std::int32_t index);
    engine::IntrusivePointer<engine::RefObject> preview_image(engine::FilePath const* path);
    engine::IntrusivePointer<engine::RefObject> folder_preview_image();
    engine::IntrusivePointer<engine::RefObject> category_icon_image();
    void read_dialog_settings(engine::XMLTagElement const* root_tag);
    template <typename PathSource>
    engine::IntrusivePointer<engine::RefObject> cached_image(engine::IntrusivePointer<engine::RefObject>& slot, std::int32_t size, PathSource&& path_source);
    std::int32_t selected_list_index();
    void remember_category_directories();
    engine::IntrusivePointer<engine::RefObject>& folder_image_slot();
    engine::IntrusivePointer<engine::RefObject>& category_image_slot();
    engine::IntrusivePointer<engine::RefObject>& no_preview_image_slot();
    engine::IntrusivePointer<engine::gui::Window>& info_window_slot();
    engine::gui::BitmapPreviewLoader* bitmap_preview_loader() const;
    void set_base_category(char const* category, engine::FilePath const& base, bool select);
    void add_home_category(std::int32_t priority);
    void add_file_system_and_recent_categories();
    void select_park_base();
};

using BrowserWindows = std::array<engine::IntrusivePointer<MultiBrowserDialog>, 14>;

inline BrowserWindows browser_windows{};
inline std::uint8_t park_browser_initialized = 0;
MultiBrowserListEntry* as_list_entry(engine::RefObject* object);
engine::gui::DialogResult choose_files(engine::gui::FileDialogFlag const* flags, char const* title, char const* default_extension, char const* identifier, engine::FilePath const* directory,
                          char const* filter, std::vector<engine::FilePath>* chosen, engine::RefObject* loader);
bool choose_file(char const* title, char const* default_extension, char const* identifier, engine::FilePath const* directory, char const* filter,
                 engine::FilePath* result, engine::RefObject* loader);

engine::FilePath& default_browser_directory();

}
