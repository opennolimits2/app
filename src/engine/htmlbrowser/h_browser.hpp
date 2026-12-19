#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/htmlbrowser/h_body.hpp"
#include "engine/htmlbrowser/h_browser_listener.hpp"
#include "engine/htmlbrowser/h_element.hpp"
#include "engine/htmlbrowser/h_layouted_block.hpp"
#include "engine/htmlbrowser/h_table.hpp"
#include "engine/htmlbrowser/h_table_part.hpp"
#include "engine/htmlbrowser/h_visible_style.hpp"
#include "engine/htmlbrowser/h_visible_style_key.hpp"
#include "engine/htmlbrowser/history_entry.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct Bitmap;
struct JobState;
struct HTMLTagElement;
struct HTMLDocument;
}

namespace engine::gui {
struct Graphics;
}

namespace engine::htmlbrowser {
inline constexpr std::size_t HISTORY_CAPACITY = 20;
inline constexpr std::size_t STYLE_KEY_COUNT = 7;

struct HBrowser {
    std::array<HistoryEntry, HISTORY_CAPACITY> history;
    std::int32_t history_count = 0;
    std::int32_t history_index = -1;
    std::array<HVisibleStyleKey, STYLE_KEY_COUNT> style_keys;
    gui::Size layout_size;
    gui::Size visible_size;
    bool has_background_color = false;
    std::uint32_t background_color = 0xffffffff;
    IntrusivePointer<Bitmap> background_bitmap;
    bool background_has_alpha = false;
    std::vector<IntrusivePointer<HVisibleStyle>> styles;
    IntrusivePointer<HBody> document;
    IntrusivePointer<HLayoutedBlock> layout_root;
    FilePath base_path;
    std::vector<HBrowserListener*> listeners;
    std::string selected_text;
    gui::Point selection_anchor;
    bool selecting = false;

    HBrowser();
    virtual ~HBrowser();
    void add_listener(HBrowserListener* listener);
    void remove_listener(HBrowserListener* listener);
    bool has_selected_text() const;
    void copy_selected_text() const;
    void push_history(char const* location, bool is_html, FilePath const& base);
    void load_html_text(std::string const& html, FilePath const& base);
    void build_document(JobState& job_state, HTMLDocument const& document);
    void layout();
    void set_sizes(gui::Size const* new_layout_size, gui::Size const* new_visible_size);
    void open_location(char const* location);
    void open(char const* path);
    void open_html(FilePath const& base, std::string const& html);
    void paint_background(gui::Graphics* graphics);
    void paint(gui::Graphics* graphics);
    IntrusivePointer<HElement> link_at(gui::Point const* point);
    void show_context_menu();
    bool begin_selection(gui::Point const* point);
    bool update_selection(gui::Point const* point);
    bool select_range(TextRange const* range);
    bool select_word_at(gui::Point const* point);
    std::int32_t link_count() const;
    IntrusivePointer<HElement> link_by_index(std::int32_t index, gui::Point* position);
    void activate_link(HElement const* element);
    void follow_link(std::string const& target);
    void back();
    void forward();
    HVisibleStyle* find_visible_style(HVisibleStyleKey const& key);
    IntrusivePointer<Bitmap> load_background_image(JobState& job_state, std::string const& path, bool* has_alpha);
    void build_children(JobState& job_state, HBlock* parent, HTMLTagElement* source, ParagraphKind heading_level, HVisibleStyleKey* key,
                        bool centered, bool is_link, std::string* link_target);
    void add_text(HBlock* parent, char const* text, HVisibleStyleKey const* key, bool centered, bool is_link,
                  std::string const* link_target);
    void build_list(JobState& job_state, HBlock* parent, HTMLTagElement* source, HVisibleStyleKey* key, ParagraphKind heading_level,
                    bool centered, bool is_link, bool nested, bool ordered);
    bool build_table(JobState& job_state, HTMLTagElement* source, HVisibleStyleKey* key, HTable* table);
    bool build_table_row(JobState& job_state, HTMLTagElement* row, HVisibleStyleKey* key, HTable* table, HTablePart* part);
    void release_document_state();
    void release_layout();
    void notify_document_changed();

private:
    static std::int32_t scaled_to_pixels(std::int32_t value);
    static std::int32_t clamped_dimension(std::int32_t value);
    static std::int32_t clamped_extent(std::int32_t value);
};

}
