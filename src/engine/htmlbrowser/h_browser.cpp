#include "engine/htmlbrowser/h_browser.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_font_cache.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/gui/pop_up_menu_callback.hpp"
#include "engine/html_document.hpp"
#include "engine/html_element.hpp"
#include "engine/html_tag_element.hpp"
#include "engine/htmlbrowser/h_anchor.hpp"
#include "engine/htmlbrowser/h_br.hpp"
#include "engine/htmlbrowser/h_browser_support.hpp"
#include "engine/htmlbrowser/h_hr.hpp"
#include "engine/htmlbrowser/h_image.hpp"
#include "engine/htmlbrowser/h_li.hpp"
#include "engine/htmlbrowser/h_list.hpp"
#include "engine/htmlbrowser/h_p.hpp"
#include "engine/htmlbrowser/h_table.hpp"
#include "engine/htmlbrowser/h_table_cell.hpp"
#include "engine/htmlbrowser/h_table_part.hpp"
#include "engine/htmlbrowser/h_text.hpp"
#include "engine/htmlbrowser/history_entry.hpp"
#include "engine/intern/shared_const_memory_file.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/shared_const_memory_blob.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/zipfile/zip_file.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace engine::htmlbrowser {

namespace {

constexpr char const* IMAGE_EXTENSIONS_FOUR[] = {".gif", ".jpg", ".png"};

bool is_image_extension(std::string const& extension) {
    if (extension.size() == 5) {
        return extension == ".jpeg";
    }
    if (extension.size() != 4) {
        return false;
    }
    return std::ranges::any_of(IMAGE_EXTENSIONS_FOUR, [&](char const* known) { return extension == known; });
}

}

void HBrowser::release_document_state() {
    document.reset();
    styles.clear();
    has_background_color = false;
    background_color = -1;
    background_bitmap.reset();
}

void HBrowser::release_layout() {
    if (layout_root == nullptr) {
        return;
    }
    layout_root.reset();
    selecting = false;
    selected_text.clear();
}

void HBrowser::notify_document_changed() {
    for (auto* listener : listeners) {
        listener->document_changed(this);
    }
}

HBrowser::HBrowser() {
    style_keys[0] = {.font_id = 1, .size = 1.2f, .line_scale = 1.1f};
    style_keys[1] = {.font_id = 1, .size = 2.3f, .line_scale = 1.1f, .bold = 1};
    style_keys[2] = {.font_id = 1, .size = 1.8f, .line_scale = 1.1f, .bold = 1};
    style_keys[3] = {.font_id = 1, .size = 1.4f, .line_scale = 1.1f, .bold = 1};
    style_keys[4] = {.font_id = 1, .size = 1.2f, .line_scale = 1.1f, .bold = 1};
    style_keys[5] = {.font_id = 1, .size = 1.0f, .line_scale = 1.1f, .bold = 1};
    style_keys[6] = {.font_id = 1, .size = 0.9f, .line_scale = 1.1f, .bold = 1};
}

HBrowser::~HBrowser() {
    listeners.clear();
    release_document_state();
    release_layout();
}

void HBrowser::add_listener(HBrowserListener* listener) {
    listeners.push_back(listener);
}

void HBrowser::remove_listener(HBrowserListener* listener) {
    auto const position = std::find(listeners.begin(), listeners.end(), listener);
    if (position == listeners.end()) {
        return;
    }
    listeners.erase(position);
}

bool HBrowser::has_selected_text() const {
    return !selected_text.empty();
}

void HBrowser::copy_selected_text() const {
    if (selected_text.empty()) {
        return;
    }
    System::set_clipboard_text(selected_text.c_str());
}

void HBrowser::push_history(char const* location, bool is_html, FilePath const& base) {
    HistoryEntry entry;
    entry.location = location;
    entry.base.assign(base);
    entry.is_html = is_html;
    auto const current = history_index;
    if (current >= 0 && history_count >= 1 && history[static_cast<std::size_t>(current)].equals(entry)) {
        return;
    }
    if (current >= 0 && static_cast<std::uint32_t>(current) >= HISTORY_CAPACITY - 1) {
        for (auto index = std::size_t{0}; index != HISTORY_CAPACITY - 1; ++index) {
            history[index].location = history[index + 1].location;
            history[index].base.assign(history[index + 1].base);
            history[index].is_html = history[index + 1].is_html;
        }
        auto& last = history[HISTORY_CAPACITY - 1];
        last.location = entry.location;
        last.base.assign(entry.base);
        last.is_html = entry.is_html;
        return;
    }
    history_index = current + 1;
    auto& slot = history[static_cast<std::size_t>(current + 1)];
    slot.location = entry.location;
    slot.base.assign(entry.base);
    slot.is_html = entry.is_html;
    history_count = history_index + 1;
}

void HBrowser::load_html_text(std::string const& html, FilePath const& base) {
    JobState job_state;
    release_document_state();
    release_layout();
    base_path.assign(base);
    base_path.append_component("dummy");
    auto blob = Tools::copy_into_shared_const_memory_blob(html.c_str(), html.size());
    FilePath const no_path;
    auto file = intern::SharedConstMemoryFile::create(blob.get(), no_path);
    if (file != nullptr) {
        HTMLDocument document;
        auto error = document.load(file.get());
        if (error != nullptr) {
            job_state.add_load_error(error);
        } else {
            build_document(job_state, document);
        }
    }
    layout();
    notify_document_changed();
}

void HBrowser::build_document(JobState& job_state, HTMLDocument const& document_source) {
    release_document_state();
    auto* const body = static_cast<HTMLTagElement*>(document_source.find_body());
    if (body == nullptr || document != nullptr) {
        return;
    }
    std::string background;
    document.reset(new HBody());
    has_background_color = body->get_color_attribute("bgcolor", &background_color);
    if (body->get_attribute("background", background)) {
        auto bitmap = load_background_image(job_state, background, &background_has_alpha);
        background_bitmap = std::move(bitmap);
    }
    auto key = style_keys[0];
    background.clear();
    build_children(job_state, document.get(), body, ParagraphKind::none, &key, false, false, &background);
}

void HBrowser::layout() {
    float const horizontal_margin = gui::scale() * 8.0f;
    float const horizontal_bias = !(horizontal_margin >= 0.0f) ? -0.49999988f : 0.5f;
    float const vertical_margin = gui::scale() * 8.0f;
    float const vertical_bias = !(vertical_margin >= 0.0f) ? -0.49999988f : 0.5f;
    auto available_width = layout_size.width;
    release_layout();
    gui::Size content_size;
    std::int32_t width = 0;
    std::int32_t height = 0;
    if (document != nullptr) {
        auto* const style = find_visible_style(style_keys[0]);
        auto* const root = new HLayoutedBlock();
        layout_root.reset(root);
        auto const margin_x = static_cast<std::int32_t>(horizontal_margin + horizontal_bias);
        auto const margin_y = static_cast<std::int32_t>(vertical_margin + vertical_bias);
        auto const double_margin_x = margin_x << 1;
        available_width -= double_margin_x;
        auto const minimum_width = document->natural_width();
        auto const requested_width = std::max(available_width, minimum_width);
        root->layout(document.get(), style, this, std::max(requested_width, 0), &content_size);
        width = content_size.width + double_margin_x;
        height = content_size.height + (margin_y << 1);
        layout_root->rect.x = margin_x;
        layout_root->rect.y = margin_y;
    }
    for (auto* listener : listeners) {
        listener->layout_changed(this, width, height);
    }
}

void HBrowser::set_sizes(gui::Size const* new_layout_size, gui::Size const* new_visible_size) {
    if (new_layout_size->width == layout_size.width && new_layout_size->height == layout_size.height &&
        new_visible_size->width == visible_size.width && new_visible_size->height == visible_size.height) {
        return;
    }
    layout_size = *new_layout_size;
    visible_size = *new_visible_size;
    layout();
}

void HBrowser::open_location(char const* location) {
    JobState job_state;
    release_document_state();
    release_layout();
    std::string path_part;
    std::string anchor;
    auto const length = std::strlen(location);
    for (auto index = std::size_t{0}; index != length; ++index) {
        if (location[index] == '#') {
            if (index + 1 < length) {
                anchor = location + index + 1;
            }
            break;
        }
        path_part.push_back(location[index]);
    }
    if (!path_part.empty()) {
        base_path.assign_string(path_part);
        auto file = open_file(base_path);
        if (file != nullptr) {
            HTMLDocument document;
            auto error = document.load(file.get());
            if (error != nullptr) {
                job_state.add_load_error(error);
            } else {
                build_document(job_state, document);
            }
        }
        layout();
        notify_document_changed();
    }
    if (anchor.empty()) {
        for (auto* listener : listeners) {
            listener->scroll_requested(this, 0);
        }
        return;
    }
    std::int32_t x = 0;
    std::int32_t y = 0;
    if (layout_root == nullptr || !layout_root->find_anchor(anchor, &x, &y)) {
        return;
    }
    y += layout_root->rect.y;
    for (auto* listener : listeners) {
        listener->scroll_requested(this, y);
    }
}

void HBrowser::open(char const* path) {
    FilePath file_path;
    file_path.assign_text(path);
    std::string extension;
    file_path.get_extension(extension);
    to_lower(extension);
    if (!is_image_extension(extension)) {
        FilePath const no_base;
        push_history(path, false, no_base);
        open_location(path);
        return;
    }
    std::string html = "<html><head></head><body><img src=\"";
    std::string escaped;
    escape_html_text(file_path.text.c_str(), escaped, false);
    html.append(escaped);
    html.append("\"></body></html>");
    FilePath directory = file_path;
    directory.reduce_to_directory();
    open_html(directory, html);
}

void HBrowser::open_html(FilePath const& base, std::string const& html) {
    std::string converted;
    zipfile::convert_latin1_to_utf8(html.c_str(), converted);
    push_history(converted.c_str(), true, base);
    load_html_text(html, base);
}

void HBrowser::back() {
    auto const index = history_index - 1;
    if (index < 0) {
        return;
    }
    history_index = index;
    auto const& entry = history[static_cast<std::size_t>(index)];
    if (!entry.is_html) {
        open_location(entry.location.c_str());
        return;
    }
    std::string text;
    zipfile::convert_utf8_to_latin1(entry.location.c_str(), text);
    load_html_text(text, history[static_cast<std::size_t>(history_index)].base);
}

void HBrowser::forward() {
    auto const index = history_index;
    if (index > history_count) {
        return;
    }
    history_index = index + 1;
    auto const& entry = history[static_cast<std::size_t>(index + 1)];
    if (!entry.is_html) {
        open_location(entry.location.c_str());
        return;
    }
    std::string text;
    zipfile::convert_utf8_to_latin1(entry.location.c_str(), text);
    load_html_text(text, history[static_cast<std::size_t>(history_index)].base);
}

HVisibleStyle* HBrowser::find_visible_style(HVisibleStyleKey const& key) {
    for (auto const& style : styles) {
        auto const& candidate = style->key;
        if (candidate.font_id == key.font_id && candidate.size == key.size && candidate.line_scale == key.line_scale &&
            candidate.bold == key.bold && candidate.italic == key.italic && candidate.underline == key.underline) {
            return style.get();
        }
    }
    auto font = gui::find_font(key.font_id, key.size, true, false, key.bold, key.italic);
    if (font.get() == nullptr) {
        return nullptr;
    }
    styles.emplace_back(new HVisibleStyle(font.get(), &key));
    return styles.back().get();
}

IntrusivePointer<Bitmap> HBrowser::load_background_image(JobState& job_state, std::string const& path, bool* has_alpha) {
    FilePath file_path;
    file_path.assign_string(path);
    std::string extension;
    file_path.get_extension(extension);
    to_lower(extension);
    *has_alpha = false;
    if (!is_image_extension(extension)) {
        return {};
    }
    FilePath resolved;
    if (file_path.text.front() == '/') {
        resolved.assign(file_path);
    } else {
        resolved.assign(base_path);
        resolved.reduce_to_directory();
        resolved.append_path(file_path);
    }
    auto bitmap = load_bitmap(job_state, resolved);
    if (bitmap.get() != nullptr) {
        *has_alpha = bitmap->alpha_type() != AlphaType::opaque;
    }
    return bitmap;
}

std::int32_t HBrowser::scaled_to_pixels(std::int32_t value) {
    auto const scaled = gui::scale() * static_cast<float>(value);
    return static_cast<std::int32_t>(scaled + rounding_bias(scaled));
}

std::int32_t HBrowser::clamped_dimension(std::int32_t value) {
    return std::max(std::min(value, MAXIMUM_DIMENSION), 1);
}

std::int32_t HBrowser::clamped_extent(std::int32_t value) {
    return std::max(std::min(value, MAXIMUM_DIMENSION), 0);
}

namespace {
constexpr std::int32_t MAXIMUM_COLUMNS = 0x400;
}

void HBrowser::add_text(HBlock* parent, char const* text, HVisibleStyleKey const* key, bool centered, bool is_link,
                        std::string const* link_target) {
    auto* const style = find_visible_style(*key);
    if (style == nullptr) {
        return;
    }
    auto* const element = new HText(text, style);
    element->centered = centered;
    element->is_link = is_link;
    element->name = *link_target;
    parent->children.emplace_back(element);
}

void HBrowser::build_list(JobState& job_state, HBlock* parent, HTMLTagElement* source, HVisibleStyleKey* key, ParagraphKind heading_level,
                          bool centered, bool is_link, bool nested, bool ordered) {
    if (heading_level > ParagraphKind::centered || is_link) {
        add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<ul> not allowed here");
        return;
    }
    auto* const list = new HList();
    IntrusivePointer<HElement> const held_list(list);
    list->nested = nested;
    list->ordered = ordered;
    parent->children.push_back(held_list);
    list->centered = centered;
    std::string no_link_target;
    for (auto const& child : source->children) {
        if (child->has_name("li")) {
            auto* const item = new HLI(nested ? ListMarker::circle : ListMarker::disc, find_visible_style(*key));
            IntrusivePointer<HElement> const held_item(item);
            item->centered = centered;
            list->children.push_back(held_item);
            build_children(job_state, item, static_cast<HTMLTagElement*>(child.get()), heading_level, key, centered, false, &no_link_target);
        } else if (child->has_name("ul")) {
            auto* const container = new HLI(ListMarker::none, find_visible_style(*key));
            IntrusivePointer<HElement> const held_container(container);
            container->centered = centered;
            list->children.push_back(held_container);
            build_list(job_state, container, static_cast<HTMLTagElement*>(child.get()), key, heading_level, centered, false, true, false);
        } else if (child->has_name("ol")) {
            auto* const container = new HLI(ListMarker::none, find_visible_style(*key));
            IntrusivePointer<HElement> const held_container(container);
            container->centered = centered;
            list->children.push_back(held_container);
            build_list(job_state, container, static_cast<HTMLTagElement*>(child.get()), key, heading_level, centered, false, true, true);
        }
    }
}

bool HBrowser::build_table_row(JobState& job_state, HTMLTagElement* row, HVisibleStyleKey* key, HTable* table, HTablePart* part) {
    bool row_counted = false;
    for (auto const& child : row->children) {
        if (child->has_name("th")) {
            add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<th> not implemented yet");
            return false;
        }
        if (!child->has_name("td")) {
            continue;
        }
        auto* const cell_tag = static_cast<HTMLTagElement*>(child.get());
        if (!row_counted) {
            part->last_row += 1;
        }
        std::int32_t column_span = 1;
        std::int32_t row_span = 1;
        cell_tag->get_integer_attribute("colspan", &column_span);
        cell_tag->get_integer_attribute("rowspan", &row_span);
        if (column_span <= 0) {
            column_span = 1;
        }
        if (row_span <= 0) {
            row_span = 1;
        }
        auto const row_index = part->last_row;
        auto& cells = part->children;
        std::int32_t column = 0;
        if (row_index == 0) {
            if (!cells.empty()) {
                auto const* last = static_cast<HTableCell const*>(cells.back().get());
                column = last->column_span + last->column;
                if (column > MAXIMUM_COLUMNS - 1) {
                    add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<table>: Too many columns");
                    return false;
                }
            }
        } else {
            if (row_index < 1) {
                add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<table>: Too many columns");
                return false;
            }
            while (true) {
                auto const occupied = std::ranges::any_of(cells, [&](IntrusivePointer<HElement> const& candidate) {
                    auto const* other = static_cast<HTableCell const*>(candidate.get());
                    return other->column <= column && other->column_span + other->column > column && other->row <= row_index &&
                           other->row_span + other->row > row_index;
                });
                if (!occupied) {
                    break;
                }
                column += 1;
                if (column == MAXIMUM_COLUMNS) {
                    add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<table>: Too many columns");
                    return false;
                }
            }
        }
        auto const remaining_columns = MAXIMUM_COLUMNS - column;
        auto* const cell = new HTableCell();
        cell->vertical_alignment = VerticalAlignment::middle;
        bool has_fixed_width = cell->width_is_fixed;
        bool has_percent_width = cell->width_is_percent;
        cell_tag->get_dimension_attribute("width", &has_fixed_width, &cell->fixed_width, &has_percent_width, &cell->percent_width);
        cell->width_is_fixed = has_fixed_width;
        cell->width_is_percent = has_percent_width;
        std::string alignment;
        if (cell_tag->get_attribute("valign", alignment)) {
            if (compare_case_insensitive_utf8(alignment.c_str(), "top") == 0) {
                cell->vertical_alignment = VerticalAlignment::top;
            } else if (compare_case_insensitive_utf8(alignment.c_str(), "bottom") == 0) {
                cell->vertical_alignment = VerticalAlignment::bottom;
            }
        }
        cell->has_box = table->border > 0;
        cell->padding = table->padding;
        cell->spacing = table->spacing;
        cell->column = column;
        cell->row = part->last_row;
        cell->column_span = column_span > 1 ? std::min(column_span, remaining_columns) : 1;
        cell->row_span = row_span;
        IntrusivePointer<HElement> const held_cell(cell);
        cells.push_back(held_cell);
        std::string empty_target;
        build_children(job_state, cell, cell_tag, ParagraphKind::none, key, false, false, &empty_target);
        row_counted = true;
    }
    return true;
}

namespace {
constexpr std::array<char const*, 6> HEADING_NAMES = {"h1", "h2", "h3", "h4", "h5", "h6"};

constexpr std::array<char const*, 6> HEADING_MESSAGES = {"<h1> not allowed here", "<h2> not allowed here", "<h3> not allowed here",
                                                         "<h4> not allowed here", "<h5> not allowed here", "<h6> not allowed here"};
}

void HBrowser::build_children(JobState& job_state, HBlock* parent, HTMLTagElement* source, ParagraphKind heading_level,
                              HVisibleStyleKey* key, bool centered, bool is_link, std::string* link_target) {
    auto const block_forbidden = heading_level > ParagraphKind::centered || is_link;
    auto const center_forbidden = heading_level == ParagraphKind::centered || heading_level == ParagraphKind::paragraph || is_link;
    auto const inline_forbidden = heading_level != ParagraphKind::none || is_link;
    auto const child_count = static_cast<std::uint32_t>(source->children.size());
    for (std::uint32_t index = 0; index != child_count; ++index) {
        auto* const child = source->children[index].get();
        if (child->is_text()) {
            add_text(parent, child->value.c_str(), key, centered, is_link, link_target);
            continue;
        }
        auto* const tag = child->as_tag();
        if (child->is_named( "br")) {
            auto* const style = find_visible_style(*key);
            if (style == nullptr) {
                continue;
            }
            auto* const line_break = new HBr();
            line_break->style = IntrusivePointer<HVisibleStyle>::retained(style);
            parent->children.emplace_back(line_break);
            continue;
        }
        if (child->is_named( "hr")) {
            parent->children.emplace_back(new HHr());
            continue;
        }
        if (child->is_named( "p")) {
            if (block_forbidden) {
                add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<p> not allowed here");
                continue;
            }
            auto* const style = find_visible_style(style_keys[0]);
            if (style == nullptr) {
                continue;
            }
            auto* const paragraph = new HP(style, ParagraphKind::paragraph);
            build_children(job_state, paragraph, tag, ParagraphKind::paragraph, key, centered, false, link_target);
            parent->children.emplace_back(paragraph);
            continue;
        }
        auto const heading = std::ranges::find_if(HEADING_NAMES, [&](char const* name) { return child->is_named( name); });
        if (heading != HEADING_NAMES.end()) {
            auto const number = static_cast<std::size_t>(heading - HEADING_NAMES.begin());
            if (block_forbidden) {
                add_job_warning_formatted(job_state, MESSAGE_FORMAT, HEADING_MESSAGES[number]);
                continue;
            }
            auto const& heading_key = style_keys[number + 1];
            auto* const style = find_visible_style(heading_key);
            if (style == nullptr) {
                continue;
            }
            auto const kind = static_cast<ParagraphKind>(static_cast<std::size_t>(ParagraphKind::heading_1) + number);
            auto* const paragraph = new HP(style, kind);
            auto local_key = heading_key.underlined_copy(0);
            build_children(job_state, paragraph, tag, kind, &local_key, centered, false, link_target);
            parent->children.emplace_back(paragraph);
            continue;
        }
        if (child->is_named( "div") || child->is_named( "address") || child->is_named( "small")) {
            if (inline_forbidden) {
                continue;
            }
            auto local_key = style_keys[0].underlined_copy(is_link);
            if (find_visible_style(style_keys[0]) == nullptr) {
                continue;
            }
            build_children(job_state, parent, tag, ParagraphKind::none, &local_key, centered, false, link_target);
            continue;
        }
        if (child->is_named( "span")) {
            if (heading_level != ParagraphKind::none) {
                continue;
            }
            auto local_key = style_keys[0].underlined_copy(is_link);
            if (find_visible_style(style_keys[0]) == nullptr) {
                continue;
            }
            build_children(job_state, parent, tag, ParagraphKind::none, &local_key, centered, is_link, link_target);
            continue;
        }
        if (child->is_named( "a")) {
            std::string href;
            if (tag->get_attribute("href", href) && !href.empty()) {
                if (is_link) {
                    add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<a> not allowed here");
                    continue;
                }
                auto const saved_underline = key->underline;
                key->underline = true;
                build_children(job_state, parent, tag, heading_level, key, centered, true, &href);
                key->underline = saved_underline;
                continue;
            }
            std::string name;
            if (tag->get_attribute("name", name) && !name.empty()) {
                parent->children.emplace_back(new HAnchor(name));
            }
            continue;
        }
        if (child->is_named( "i")) {
            auto const saved = key->italic;
            key->italic = true;
            build_children(job_state, parent, tag, heading_level, key, centered, is_link, link_target);
            key->italic = saved;
            continue;
        }
        if (child->is_named( "b")) {
            auto const saved = key->bold;
            key->bold = true;
            build_children(job_state, parent, tag, heading_level, key, centered, is_link, link_target);
            key->bold = saved;
            continue;
        }
        if (child->is_named( "u")) {
            auto const saved = key->underline;
            key->underline = true;
            build_children(job_state, parent, tag, heading_level, key, centered, is_link, link_target);
            key->underline = saved;
            continue;
        }
        if (child->is_named( "tt")) {
            auto const saved_font = key->font_id;
            auto const saved_size = key->size;
            key->font_id = 0;
            key->size = saved_size * 0.8f;
            build_children(job_state, parent, tag, heading_level, key, centered, is_link, link_target);
            key->font_id = saved_font;
            key->size = saved_size;
            continue;
        }
        if (child->is_named( "center")) {
            if (center_forbidden) {
                add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<center> not allowed here");
                continue;
            }
            auto* const style = find_visible_style(style_keys[0]);
            if (style == nullptr) {
                continue;
            }
            auto* const paragraph = new HP(style, ParagraphKind::centered);
            build_children(job_state, paragraph, tag, ParagraphKind::centered, key, true, false, link_target);
            parent->children.emplace_back(paragraph);
            continue;
        }
        if (child->is_named( "img")) {
            std::string source_text;
            if (!tag->get_attribute("src", source_text)) {
                continue;
            }
            std::int32_t width = 0;
            std::int32_t height = 0;
            auto const has_width = tag->get_integer_attribute("width", &width);
            if (has_width) {
                width = clamped_dimension(scaled_to_pixels(width));
            }
            auto const has_height = tag->get_integer_attribute("height", &height);
            if (has_height) {
                height = clamped_dimension(scaled_to_pixels(height));
            }
            std::int32_t border = 0;
            auto const has_border = tag->get_integer_attribute("border", &border);
            if (has_border) {
                border = clamped_extent(border);
            }
            auto has_alpha = false;
            auto bitmap = load_background_image(job_state, source_text, &has_alpha);
            if (bitmap.get() == nullptr) {
                continue;
            }
            auto const bitmap_width = bitmap->size.width;
            auto const bitmap_height = bitmap->size.height;
            auto const final_width = has_width ? width : scaled_to_pixels(bitmap_width);
            auto const final_height = has_height ? height : scaled_to_pixels(bitmap_height);
            if (final_width != bitmap_width || final_height != bitmap_height) {
                bitmap->resize(BitmapSize{.width = final_width, .height = final_height}, true, true);
            }
            auto* const image = new HImage();
            image->has_alpha = has_alpha;
            image->is_link = is_link;
            image->name = *link_target;
            image->image = bitmap;
            image->centered = centered;
            if (has_border) {
                if (image->is_link) {
                    image->link_border_width = border;
                } else {
                    image->border_width = border;
                }
            }
            parent->children.emplace_back(image);
            continue;
        }
        if (child->is_named( "ul")) {
            build_list(job_state, parent, tag, key, heading_level, centered, is_link, false, false);
            continue;
        }
        if (child->is_named( "ol")) {
            build_list(job_state, parent, tag, key, heading_level, centered, is_link, false, true);
            continue;
        }
        if (child->is_named( "table")) {
            if (block_forbidden) {
                add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<center> not allowed here");
                continue;
            }
            std::string background;
            auto* const table = new HTable();
            IntrusivePointer<HElement> held_table(table);
            table->centered = centered;
            tag->get_integer_attribute("border", &table->border);
            table->border = clamped_extent(table->border);
            tag->get_integer_attribute("cellpadding", &table->padding);
            table->padding = clamped_extent(table->padding);
            tag->get_integer_attribute("cellspacing", &table->spacing);
            table->spacing = clamped_extent(table->spacing);
            if (tag->get_attribute("background", background)) {
                auto bitmap = load_background_image(job_state, background, &table->background_has_alpha);
                table->background = std::move(bitmap);
            }
            bool has_fixed_width = table->width_is_fixed;
            bool has_percent_width = table->width_is_percent;
            tag->get_dimension_attribute("width", &has_fixed_width, &table->fixed_width, &has_percent_width, &table->percent_width);
            table->width_is_fixed = has_fixed_width;
            table->width_is_percent = has_percent_width;
            if (build_table(job_state, tag, key, table)) {
                parent->children.push_back(std::move(held_table));
            }
        }
    }
}

bool HBrowser::build_table(JobState& job_state, HTMLTagElement* source, HVisibleStyleKey* key, HTable* table) {
    bool header_seen = false;
    bool footer_seen = false;
    bool body_seen = false;
    bool row_seen = false;
    for (auto const& owned_child : source->children) {
        auto* const child = owned_child.get();
        if (child->has_name("thead")) {
            if (header_seen) {
                add_job_warning_formatted(job_state, MESSAGE_FORMAT, "More than one <thead>");
                return false;
            }
            table->header.reset(table->create_table_part());
            for (auto const& row : child->as_tag()->children) {
                if (row->has_name("tr") && !build_table_row(job_state, row->as_tag(), key, table, table->header.get())) {
                    return false;
                }
            }
            header_seen = true;
            continue;
        }
        if (child->has_name("tfoot")) {
            if (footer_seen) {
                add_job_warning_formatted(job_state, MESSAGE_FORMAT, "More than one <tfoot>");
                return false;
            }
            table->footer.reset(table->create_table_part());
            for (auto const& row : child->as_tag()->children) {
                if (row->has_name("tr") && !build_table_row(job_state, row->as_tag(), key, table, table->footer.get())) {
                    return false;
                }
            }
            footer_seen = true;
            continue;
        }
        if (child->has_name("tbody")) {
            if (row_seen) {
                add_job_warning_formatted(job_state, MESSAGE_FORMAT, "Invalid <tbody> after <tr>");
                return false;
            }
            if (table->body == nullptr) {
                table->body.reset(table->create_table_part());
            }
            for (auto const& row : child->as_tag()->children) {
                if (row->has_name("tr") && !build_table_row(job_state, row->as_tag(), key, table, table->body.get())) {
                    return false;
                }
            }
            body_seen = true;
            row_seen = false;
            continue;
        }
        if (child->has_name("tr")) {
            if (body_seen) {
                add_job_warning_formatted(job_state, MESSAGE_FORMAT, "Invalid <tr> after <tbody>");
                return false;
            }
            if (table->body == nullptr) {
                table->body.reset(table->create_table_part());
            }
            if (!build_table_row(job_state, child->as_tag(), key, table, table->body.get())) {
                return false;
            }
            body_seen = false;
            row_seen = true;
        }
    }
    std::int32_t expected = table->header != nullptr ? table->header->normalized_extent() : -1;
    if (table->footer != nullptr) {
        auto const extent = table->footer->normalized_extent();
        if (expected == -1) {
            expected = extent;
        } else if (extent != expected) {
            add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<table>: Number of columns do not match");
            return false;
        }
    }
    if (table->body != nullptr) {
        auto const extent = table->body->normalized_extent();
        if (expected != -1 && extent != expected) {
            add_job_warning_formatted(job_state, MESSAGE_FORMAT, "<table>: Number of columns do not match");
            return false;
        }
    }
    return true;
}

namespace {
constexpr gui::Point UNBOUNDED_LIMIT = {.x = -1, .y = -1};

void add_menu_entry(gui::MenuItemMenu* menu, char const* text, bool enabled, std::function<void()> action) {
    auto const added = menu->add_text_item(text);
    added.item->as_gui_object()->set_enabled(enabled);
    added.item->action = std::move(action);
}

bool is_later_in_reading_order(gui::Point const& candidate, gui::Point const& other) {
    if (candidate.y != other.y) {
        return candidate.y > other.y;
    }
    return candidate.x > other.x;
}
}

void HBrowser::paint_background(gui::Graphics* graphics) {
    if (background_bitmap == nullptr || background_has_alpha) {
        graphics->set_color(has_background_color ? static_cast<std::uint32_t>(background_color) : 0xffffffffu);
        gui::Rect const area = {.x = 0, .y = 0, .width = visible_size.width, .height = visible_size.height};
        graphics->fill_rect(&area);
        if (background_bitmap == nullptr) {
            return;
        }
    }
    auto const previous = graphics->set_blend_mode(background_has_alpha ? gui::BlendMode::alpha_blend : gui::BlendMode::copy);
    auto const tile_width = background_bitmap->size.width;
    auto const tile_height = background_bitmap->size.height;
    if (tile_width != 0 && tile_height != 0 && visible_size.height >= 1 && visible_size.width >= 1) {
        auto const* tile = background_bitmap.get();
        for (std::int32_t y = 0; y < visible_size.height; y += tile_height) {
            for (std::int32_t x = 0; x < visible_size.width; x += tile_width) {
                graphics->draw_bitmap(x, y, tile);
            }
        }
    }
    graphics->set_blend_mode(previous);
}

void HBrowser::paint(gui::Graphics* graphics) {
    paint_background(graphics);
    if (layout_root != nullptr) {
        layout_root->paint(graphics);
    }
}

IntrusivePointer<HElement> HBrowser::link_at(gui::Point const* point) {
    if (layout_root == nullptr) {
        return {};
    }
    return layout_root->find_link_at(point);
}

void HBrowser::show_context_menu() {
    IntrusivePointer<gui::MenuItemMenu> const menu(new gui::MenuItemMenu());
    add_menu_entry(menu.get(), "Copy", !selected_text.empty(), [this] { copy_selected_text(); });
    gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    pop_up.show(0, nullptr);
}

bool HBrowser::begin_selection(gui::Point const* point) {
    auto changed = false;
    if (selecting || !selected_text.empty()) {
        selecting = false;
        selected_text.clear();
        if (layout_root == nullptr) {
            return true;
        }
        layout_root->clear_selection();
        changed = true;
    }
    if (layout_root == nullptr) {
        return changed;
    }
    selection_anchor = *point;
    selecting = true;
    return changed;
}

bool HBrowser::update_selection(gui::Point const* point) {
    if (layout_root == nullptr || !selecting) {
        return false;
    }
    auto later = *point;
    auto earlier = selection_anchor;
    if (is_later_in_reading_order(selection_anchor, *point)) {
        later = selection_anchor;
        earlier = *point;
    }
    auto const left = std::min(selection_anchor.x, point->x);
    auto const top = std::min(selection_anchor.y, point->y);
    auto const right = std::max(selection_anchor.x, point->x);
    auto const bottom = std::max(selection_anchor.y, point->y);
    gui::Rect const area = {.x = left, .y = top, .width = right - left, .height = bottom - top};
    if (!layout_root->any_element_intersects(&area)) {
        return layout_root->clear_selection();
    }
    TextRange selection;
    auto first = layout_root->character_position_at(&earlier);
    if (first.element.get() == nullptr) {
        auto limit = UNBOUNDED_LIMIT;
        layout_root->closest_start_position(&earlier, &limit, &first);
        if (first.element.get() == nullptr) {
            return layout_root->clear_selection();
        }
    }
    selection.start_element = std::move(first.element);
    selection.start = first.position;
    auto second = layout_root->character_position_at(&later);
    if (second.element.get() != nullptr) {
        selection.end_element = std::move(second.element);
        selection.end = second.position;
        return select_range(&selection);
    }
    auto limit = UNBOUNDED_LIMIT;
    layout_root->closest_end_position(&later, &limit, &second);
    if (second.element.get() != nullptr) {
        selection.end_element = std::move(second.element);
        selection.end = second.position;
        return select_range(&selection);
    }
    return layout_root->clear_selection();
}

bool HBrowser::select_range(TextRange const* range) {
    if (layout_root == nullptr) {
        return false;
    }
    auto state = SelectionPhase::before;
    selected_text.clear();
    std::vector<ElementPlacement> segments;
    gui::Point const offset = {};
    layout_root->collect_placements(&segments, &offset);
    std::sort(segments.begin(), segments.end(), [](ElementPlacement const& left, ElementPlacement const& right) {
        if (left.position.y != right.position.y) {
            return left.position.y < right.position.y;
        }
        return left.position.x < right.position.x;
    });
    auto selected = false;
    for (auto const& segment : segments) {
        if (segment.element->update_selection(range, &state, &selected_text) != 0) {
            selected = true;
        }
    }
    return selected;
}

bool HBrowser::select_word_at(gui::Point const* point) {
    auto changed = false;
    if (selecting || !selected_text.empty()) {
        selecting = false;
        selected_text.clear();
        if (layout_root == nullptr) {
            return true;
        }
        layout_root->clear_selection();
        changed = true;
    }
    if (layout_root == nullptr) {
        return changed;
    }
    auto hit = layout_root->character_position_at(point);
    if (hit.element.get() == nullptr) {
        return changed;
    }
    auto const range = hit.element->word_at(hit.position);
    auto const selected = select_range(&range);
    return changed || selected;
}

std::int32_t HBrowser::link_count() const {
    if (layout_root == nullptr) {
        return 0;
    }
    return layout_root->link_count();
}

IntrusivePointer<HElement> HBrowser::link_by_index(std::int32_t index, gui::Point* position) {
    if (layout_root == nullptr) {
        return {};
    }
    *position = {};
    if (index < 0) {
        return {};
    }
    auto const* block = layout_root.get();
    gui::Point offset = {};
    while (true) {
        offset = {.x = offset.x + block->rect.x, .y = offset.y + block->rect.y};
        *position = offset;
        for (auto const& item : block->elements) {
            if (!item->is_link) {
                continue;
            }
            if (index == 0) {
                return item;
            }
            index -= 1;
        }
        HLayoutedBlock const* next = nullptr;
        for (auto const& child : block->blocks) {
            auto const remaining = index - child->link_count();
            if (remaining < 0) {
                next = child.get();
                break;
            }
            index = remaining;
        }
        if (next == nullptr) {
            return {};
        }
        block = next;
    }
}

void HBrowser::activate_link(HElement const* element) {
    if (!element->is_link || element->name.empty()) {
        return;
    }
    follow_link(element->name);
}

void HBrowser::follow_link(std::string const& target) {
    if (target.empty()) {
        return;
    }
    if (target[0] != '/' && target.find(':') != std::string::npos) {
        gui::open_url(target.c_str());
        return;
    }
    FilePath path;
    if (target[0] == '#') {
        path.assign(base_path);
        path.append(target.c_str());
        open(path.text.c_str());
        return;
    }
    path.assign_string(target);
    if (path.text.c_str()[0] != '/') {
        FilePath resolved = base_path;
        resolved.reduce_to_directory();
        resolved.append_path(path);
        path.assign_moved(resolved);
    }
    open(path.text.c_str());
}
}
