#include "engine/sdl/native_console_window_controller.hpp"

#include "engine/file_system.hpp"
#include "engine/gui/raster_font.hpp"
#include "engine/sdl/console_text_color.hpp"
#include "engine/sdl/sdl_native_console_window.hpp"
#include "engine/utf8_encoding.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine::sdl {
namespace {
constexpr int CONTENT_WIDTH = 386;

constexpr int CONTENT_HEIGHT = 324;

constexpr int MINIMUM_CONTENT_WIDTH = 213;

constexpr int MINIMUM_CONTENT_HEIGHT = 107;

constexpr double NIB_SCREEN_HEIGHT = 878.0;

constexpr double SCROLL_VIEW_MARGIN = 10.0;

constexpr double BORDER_WIDTH = 1.0;

constexpr double LINE_FRAGMENT_PADDING = 5.0;

constexpr double FONT_SIZE = 12.0;

constexpr std::int32_t TAB_STOP_COUNT = 12;

constexpr double VERTICAL_PAGE_SCROLL = 10.0;

constexpr double KNOB_WIDTH = 7.0;

constexpr double KNOB_INSET = 2.0;

constexpr std::size_t MAXIMUM_TEXT_LENGTH = 15000;

constexpr std::uint32_t FIRST_PRINTABLE_CHARACTER = 0x20;

constexpr std::uint32_t DELETE_CHARACTER = 0x7f;

constexpr std::uint32_t NEXT_LINE_CHARACTER = 0x85;

constexpr std::uint32_t LINE_SEPARATOR = 0x2028;

constexpr std::uint32_t PARAGRAPH_SEPARATOR = 0x2029;

constexpr std::uint32_t REPLACEMENT_CHARACTER = 0xfffd;

constexpr std::uint32_t FIRST_SURROGATE_OFFSET = 0x10000;

constexpr std::uint32_t SURROGATE_PAYLOAD_BITS = 10;

constexpr ConsoleTextColor WINDOW_BACKGROUND_COLOR = {.red = 1.0f, .green = 1.0f, .blue = 1.0f, .alpha = 1.0f};

constexpr ConsoleTextColor TEXT_BACKGROUND_COLOR = {.red = 1.0f, .green = 1.0f, .blue = 1.0f, .alpha = 1.0f};

constexpr ConsoleTextColor BORDER_COLOR = {.red = 229.0f / 255.0f, .green = 229.0f / 255.0f, .blue = 229.0f / 255.0f, .alpha = 1.0f};

constexpr ConsoleTextColor DEFAULT_TEXT_COLOR = {.red = 0.0f, .green = 0.0f, .blue = 0.0f, .alpha = 1.0f};

constexpr ConsoleTextColor SELECTED_TEXT_COLOR = {.red = 0.0f, .green = 0.0f, .blue = 0.0f, .alpha = 1.0f};

constexpr ConsoleTextColor SELECTION_COLOR = {.red = 179.0f / 255.0f, .green = 215.0f / 255.0f, .blue = 1.0f, .alpha = 1.0f};

constexpr ConsoleTextColor INACTIVE_SELECTION_COLOR = {.red = 220.0f / 255.0f, .green = 220.0f / 255.0f, .blue = 220.0f / 255.0f, .alpha = 1.0f};

constexpr ConsoleTextColor KNOB_COLOR = {.red = 0.0f, .green = 0.0f, .blue = 0.0f, .alpha = 0.5f};

struct CurrentContextScope {
    SDL_Window* window = SDL_GL_GetCurrentWindow();
    SDL_GLContext context = SDL_GL_GetCurrentContext();

    CurrentContextScope() = default;
    CurrentContextScope(CurrentContextScope const&) = delete;
    CurrentContextScope& operator=(CurrentContextScope const&) = delete;

    ~CurrentContextScope() {
        if (SDL_GL_GetCurrentContext() != context) {
            SDL_GL_MakeCurrent(window, context);
        }
    }
};

struct ConsoleCanvas {
    std::uint32_t* pixels = nullptr;
    std::int32_t width = 0;
    std::int32_t height = 0;
    double scale = 1.0;
    std::int32_t clip_left = 0;
    std::int32_t clip_top = 0;
    std::int32_t clip_right = 0;
    std::int32_t clip_bottom = 0;
};

struct CodePoint {
    std::uint32_t value = 0;
    std::size_t units = 1;
};

std::uint32_t blended_channel(std::uint32_t pixel, std::uint32_t shift, float channel, double alpha) {
    auto const destination = static_cast<double>((pixel >> shift) & 0xffu);
    auto const value = destination + (static_cast<double>(channel) * 255.0 - destination) * alpha;
    return static_cast<std::uint32_t>(std::lround(std::clamp(value, 0.0, 255.0))) << shift;
}

void blend_pixel(ConsoleCanvas const& canvas, std::int32_t column, std::int32_t row, ConsoleTextColor color, double coverage) {
    if (coverage <= 0.0 || column < canvas.clip_left || row < canvas.clip_top || column >= canvas.clip_right || row >= canvas.clip_bottom) {
        return;
    }
    auto& pixel = canvas.pixels[static_cast<std::size_t>(row) * static_cast<std::size_t>(canvas.width) + static_cast<std::size_t>(column)];
    auto const alpha = coverage * static_cast<double>(color.alpha);
    pixel = 0xff000000u | blended_channel(pixel, 16, color.red, alpha) | blended_channel(pixel, 8, color.green, alpha) |
            blended_channel(pixel, 0, color.blue, alpha);
}

std::int32_t to_pixels(double points, double scale) {
    return static_cast<std::int32_t>(std::lround(points * scale));
}

void draw_glyph(ConsoleCanvas const& canvas, gui::RasterFont const& font, std::uint32_t code_point, std::int32_t left, std::int32_t top,
                std::uint32_t color) {
    gui::GlyphMetrics metrics;
    font.reset_kerning();
    if (!font.glyph_metrics(code_point, &metrics)) {
        return;
    }
    font.begin_glyph();
    auto const rows = static_cast<std::int32_t>(font.height());
    for (std::int32_t row = 0; row < rows; ++row) {
        auto const y = top + row;
        if (y < canvas.clip_top || y >= canvas.clip_bottom) {
            continue;
        }
        for (std::int32_t column = 0; column < metrics.pixel_width; ++column) {
            auto const x = left + column;
            if (x < canvas.clip_left || x >= canvas.clip_right) {
                continue;
            }
            font.draw_glyph_pixel(column, row, canvas.pixels + static_cast<std::ptrdiff_t>(y) * canvas.width + x, color, true);
        }
    }
}

void fill_rectangle(ConsoleCanvas const& canvas, ConsoleViewRectangle const& rectangle, ConsoleTextColor color) {
    auto const left = std::max(to_pixels(rectangle.x, canvas.scale), canvas.clip_left);
    auto const top = std::max(to_pixels(rectangle.y, canvas.scale), canvas.clip_top);
    auto const right = std::min(to_pixels(rectangle.x + rectangle.width, canvas.scale), canvas.clip_right);
    auto const bottom = std::min(to_pixels(rectangle.y + rectangle.height, canvas.scale), canvas.clip_bottom);
    for (auto row = top; row < bottom; ++row) {
        for (auto column = left; column < right; ++column) {
            blend_pixel(canvas, column, row, color, 1.0);
        }
    }
}

void fill_rounded_rectangle(ConsoleCanvas const& canvas, ConsoleViewRectangle const& rectangle, double radius, ConsoleTextColor color) {
    auto const left = std::max(static_cast<std::int32_t>(std::floor(rectangle.x * canvas.scale)), canvas.clip_left);
    auto const top = std::max(static_cast<std::int32_t>(std::floor(rectangle.y * canvas.scale)), canvas.clip_top);
    auto const right = std::min(static_cast<std::int32_t>(std::ceil((rectangle.x + rectangle.width) * canvas.scale)), canvas.clip_right);
    auto const bottom = std::min(static_cast<std::int32_t>(std::ceil((rectangle.y + rectangle.height) * canvas.scale)), canvas.clip_bottom);
    auto const inner_left = rectangle.x + radius;
    auto const inner_right = rectangle.x + rectangle.width - radius;
    auto const inner_top = rectangle.y + radius;
    auto const inner_bottom = rectangle.y + rectangle.height - radius;
    for (auto row = top; row < bottom; ++row) {
        auto const y = (static_cast<double>(row) + 0.5) / canvas.scale;
        for (auto column = left; column < right; ++column) {
            auto const x = (static_cast<double>(column) + 0.5) / canvas.scale;
            auto const outside_x = std::max({inner_left - x, x - inner_right, 0.0});
            auto const outside_y = std::max({inner_top - y, y - inner_bottom, 0.0});
            auto const distance = std::sqrt(outside_x * outside_x + outside_y * outside_y) - radius;
            blend_pixel(canvas, column, row, color, std::clamp(0.5 - distance * canvas.scale, 0.0, 1.0));
        }
    }
}

bool is_high_surrogate_unit(char16_t unit) {
    return (unit & 0xfc00) == 0xd800;
}

bool is_low_surrogate_unit(char16_t unit) {
    return (unit & 0xfc00) == 0xdc00;
}

CodePoint code_point_at(std::u16string const& text, std::size_t index) {
    auto const unit = text[index];
    if (is_high_surrogate_unit(unit) && index + 1 < text.size() && is_low_surrogate_unit(text[index + 1])) {
        auto const high = static_cast<std::uint32_t>(unit - 0xd800);
        auto const low = static_cast<std::uint32_t>(text[index + 1] - 0xdc00);
        return {.value = FIRST_SURROGATE_OFFSET + (high << SURROGATE_PAYLOAD_BITS) + low, .units = 2};
    }
    return {.value = unit, .units = 1};
}

bool is_paragraph_separator(std::uint32_t code_point) {
    return code_point == '\n' || code_point == '\r' || code_point == NEXT_LINE_CHARACTER || code_point == LINE_SEPARATOR ||
           code_point == PARAGRAPH_SEPARATOR;
}

bool is_breaking_space(std::uint32_t code_point) {
    return code_point == ' ' || code_point == '\t';
}

bool is_invisible(std::uint32_t code_point) {
    return code_point <= FIRST_PRINTABLE_CHARACTER || code_point == DELETE_CHARACTER || is_paragraph_separator(code_point);
}

bool is_digit(std::uint32_t code_point) {
    return code_point >= '0' && code_point <= '9';
}

bool allows_break_after(std::uint32_t code_point, std::u16string const& text, std::size_t next) {
    if (code_point != '-' && code_point != '/') {
        return false;
    }
    return next < text.size() && !is_digit(text[next]);
}

bool is_word_unit(char16_t unit) {
    return (unit >= '0' && unit <= '9') || (unit >= 'a' && unit <= 'z') || (unit >= 'A' && unit <= 'Z') || unit == '_' || unit >= 0x80;
}

enum class CharacterClass : std::int32_t {
    paragraph_separator = 0,
    breaking_space = 1,
    word = 2,
    other = 3,
};

CharacterClass unit_class(char16_t unit) {
    if (is_paragraph_separator(unit)) {
        return CharacterClass::paragraph_separator;
    }
    if (is_breaking_space(unit)) {
        return CharacterClass::breaking_space;
    }
    if (is_word_unit(unit)) {
        return CharacterClass::word;
    }
    return CharacterClass::other;
}

std::size_t adjusted_position(std::size_t position, std::size_t location, std::size_t length, std::size_t inserted) {
    if (position >= location + length) {
        return position - length + inserted;
    }
    if (position > location) {
        return location;
    }
    return position;
}

void split_run_at(std::vector<ConsoleTextRun>& runs, std::size_t position) {
    std::size_t begin = 0;
    for (auto run = runs.begin(); run != runs.end(); ++run) {
        if (position > begin && position < run->end) {
            runs.insert(run, {.end = position, .color = run->color});
            return;
        }
        begin = run->end;
    }
}
}

NativeConsoleWindowController::~NativeConsoleWindowController() {
    if (SDL_WasInit(SDL_INIT_VIDEO) == 0) {
        return;
    }
    CurrentContextScope const context;
    if (texture != nullptr) {
        SDL_DestroyTexture(texture);
    }
    if (renderer != nullptr) {
        SDL_DestroyRenderer(renderer);
    }
    if (native_window != nullptr) {
        SDL_DestroyWindow(native_window);
    }
}

SDL_Window* NativeConsoleWindowController::window() {
    if (native_window != nullptr) {
        return native_window;
    }
    auto x = static_cast<int>(SDL_WINDOWPOS_UNDEFINED);
    auto y = static_cast<int>(SDL_WINDOWPOS_UNDEFINED);
    SDL_Rect usable = {};
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) {
        auto const top_margin = NIB_SCREEN_HEIGHT - 435.0 - CONTENT_HEIGHT;
        x = usable.x + static_cast<int>(std::lround((usable.w - CONTENT_WIDTH) * 242.0 / (1440.0 - CONTENT_WIDTH)));
        y = usable.y + static_cast<int>(std::lround((usable.h - CONTENT_HEIGHT) * top_margin / (NIB_SCREEN_HEIGHT - CONTENT_HEIGHT)));
    }
    SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
    CurrentContextScope const context;
    native_window = SDL_CreateWindow("NL3DNativeConsole", CONTENT_WIDTH, CONTENT_HEIGHT,
                                     SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (native_window == nullptr) {
        return nullptr;
    }
    SDL_SetWindowPosition(native_window, x, y);
    SDL_SetWindowMinimumSize(native_window, MINIMUM_CONTENT_WIDTH, MINIMUM_CONTENT_HEIGHT);
    renderer = SDL_CreateRenderer(native_window, nullptr);
    return native_window;
}

bool NativeConsoleWindowController::is_visible() const {
    if (native_window == nullptr) {
        return false;
    }
    auto const flags = SDL_GetWindowFlags(native_window);
    return (flags & SDL_WINDOW_HIDDEN) == 0 && (flags & SDL_WINDOW_MINIMIZED) == 0;
}

void NativeConsoleWindowController::show_window() {
    auto* const shown = window();
    if (shown == nullptr) {
        return;
    }
    if ((SDL_GetWindowFlags(shown) & SDL_WINDOW_MINIMIZED) != 0) {
        SDL_RestoreWindow(shown);
    }
    SDL_ShowWindow(shown);
    SDL_RaiseWindow(shown);
    needs_display = true;
    display_if_needed();
}

void NativeConsoleWindowController::close() {
    if (native_window == nullptr) {
        return;
    }
    selecting = false;
    dragging_knob = false;
    SDL_HideWindow(native_window);
}

void NativeConsoleWindowController::add_text(std::u16string added, ConsoleTextColor color, bool, bool, bool, bool) {
    window();
    auto const visible = is_visible();
    auto length = added.size();
    if (length > MAXIMUM_TEXT_LENGTH) {
        added = added.substr(length - MAXIMUM_TEXT_LENGTH);
        length = added.size();
    }
    if (length == 0) {
        return;
    }
    auto location = text.size();
    auto const total = location + length;
    if (total > MAXIMUM_TEXT_LENGTH) {
        replace_characters(0, total - MAXIMUM_TEXT_LENGTH, std::u16string());
        location = text.size();
    }
    replace_characters(location, 0, added);
    set_text_color(color, location, length);
    if (visible) {
        scroll_range_to_visible(location, length);
    }
    display_if_needed();
}

void NativeConsoleWindowController::replace_characters(std::size_t location, std::size_t length, std::u16string const& replacement) {
    auto const inserted = replacement.size();
    std::vector<ConsoleTextRun> remaining;
    std::size_t previous_end = 0;
    for (auto const& run : runs) {
        auto const end = adjusted_position(run.end, location, length, 0);
        if (end > previous_end) {
            remaining.push_back({.end = end, .color = run.color});
            previous_end = end;
        }
    }
    runs = std::move(remaining);
    if (inserted != 0) {
        if (runs.empty()) {
            runs.push_back({.end = inserted, .color = DEFAULT_TEXT_COLOR});
        } else {
            auto run = location == 0 ? runs.begin() : std::find_if(runs.begin(), runs.end(), [&](ConsoleTextRun const& candidate) {
                return candidate.end >= location;
            });
            if (run == runs.end()) {
                run = runs.end() - 1;
            }
            for (; run != runs.end(); ++run) {
                run->end += inserted;
            }
        }
    }
    text.replace(location, length, replacement);
    selection_anchor = adjusted_position(selection_anchor, location, length, inserted);
    selection = {.begin = adjusted_position(selection.begin, location, length, inserted),
                 .end = adjusted_position(selection.end, location, length, inserted)};
    needs_layout = true;
    needs_display = true;
}

void NativeConsoleWindowController::set_text_color(ConsoleTextColor color, std::size_t location, std::size_t length) {
    if (length == 0) {
        return;
    }
    split_run_at(runs, location);
    split_run_at(runs, location + length);
    std::size_t begin = 0;
    for (auto& run : runs) {
        if (begin >= location && run.end <= location + length) {
            run.color = color;
        }
        begin = run.end;
    }
    needs_display = true;
}

void NativeConsoleWindowController::scroll_range_to_visible(std::size_t location, std::size_t length) {
    update_layout();
    if (fragments.empty()) {
        return;
    }
    auto const first = fragment_index_at(location);
    auto const last = fragment_index_at(length == 0 ? location : location + length - 1);
    auto const top = static_cast<double>(first) * line_height;
    auto const bottom = static_cast<double>(last + 1) * line_height;
    auto const visible_height = clip_rectangle().height;
    if (top < scroll_offset) {
        scroll_to(top);
        return;
    }
    if (bottom > scroll_offset + visible_height) {
        scroll_to(std::min(bottom - visible_height, top));
    }
}

void NativeConsoleWindowController::display_if_needed() {
    if (!needs_display || !is_visible()) {
        return;
    }
    display();
}

void NativeConsoleWindowController::display() {
    needs_display = false;
    if (renderer == nullptr) {
        return;
    }
    CurrentContextScope const context;
    int window_width = 0;
    int window_height = 0;
    SDL_GetWindowSize(native_window, &window_width, &window_height);
    if (window_width <= 0 || window_height <= 0) {
        return;
    }
    int output_width = 0;
    int output_height = 0;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &output_width, &output_height) || output_width <= 0 || output_height <= 0) {
        output_width = window_width;
        output_height = window_height;
    }
    pixel_scale = static_cast<double>(output_width) / static_cast<double>(window_width);
    update_layout();
    scroll_offset = std::clamp(scroll_offset, 0.0, maximum_scroll_offset());
    if (texture == nullptr || texture_width != output_width || texture_height != output_height) {
        if (texture != nullptr) {
            SDL_DestroyTexture(texture);
        }
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, output_width, output_height);
        texture_width = output_width;
        texture_height = output_height;
        if (texture == nullptr) {
            return;
        }
    }
    pixels.assign(static_cast<std::size_t>(output_width) * static_cast<std::size_t>(output_height), WINDOW_BACKGROUND_COLOR.packed());
    ConsoleCanvas canvas = {.pixels = pixels.data(),
                            .width = output_width,
                            .height = output_height,
                            .scale = pixel_scale,
                            .clip_left = 0,
                            .clip_top = 0,
                            .clip_right = output_width,
                            .clip_bottom = output_height};
    auto const clip = clip_rectangle();
    fill_rectangle(canvas,
                   {.x = clip.x - BORDER_WIDTH, .y = clip.y - BORDER_WIDTH, .width = clip.width + 2.0 * BORDER_WIDTH,
                    .height = clip.height + 2.0 * BORDER_WIDTH},
                   BORDER_COLOR);
    fill_rectangle(canvas, clip, TEXT_BACKGROUND_COLOR);
    canvas.clip_left = to_pixels(clip.x, pixel_scale);
    canvas.clip_top = to_pixels(clip.y, pixel_scale);
    canvas.clip_right = to_pixels(clip.x + clip.width, pixel_scale);
    canvas.clip_bottom = to_pixels(clip.y + clip.height, pixel_scale);
    auto const text_x = clip.x + LINE_FRAGMENT_PADDING;
    auto const active_selection_color = focused ? SELECTION_COLOR : INACTIVE_SELECTION_COLOR;
    for (std::size_t row = 0; row < fragments.size(); ++row) {
        auto const line_top = clip.y + static_cast<double>(row) * line_height - scroll_offset;
        if (line_top + line_height <= clip.y || line_top >= clip.y + clip.height) {
            continue;
        }
        auto const& fragment = fragments[row];
        auto const characters = fragment_characters(fragment);
        auto const line_end = characters.empty() ? 0.0 : characters.back().x + characters.back().advance;
        auto const selected_begin = std::max(selection.begin, fragment.begin);
        auto const selected_end = std::min(selection.end, fragment.end);
        if (selected_begin < selected_end || (selection.begin <= fragment.begin && selection.end > fragment.end)) {
            auto from = line_end;
            auto to = line_end;
            for (auto const& character : characters) {
                if (character.index == selected_begin) {
                    from = character.x;
                }
                if (character.index == selected_end) {
                    to = character.x;
                }
            }
            auto const ends_with_separator = !characters.empty() && is_paragraph_separator(characters.back().code_point);
            auto const reaches_edge = selection.end > fragment.end || (ends_with_separator && selected_end == fragment.end);
            auto const right = reaches_edge ? clip.x + clip.width : text_x + to;
            fill_rectangle(canvas, {.x = text_x + from, .y = line_top, .width = right - text_x - from, .height = line_height}, active_selection_color);
        }
        auto const* const raster = font != nullptr ? font->as_raster_font() : nullptr;
        if (raster == nullptr) {
            continue;
        }
        auto const line_pixel_top = to_pixels(line_top, pixel_scale);
        for (auto const& character : characters) {
            if (is_invisible(character.code_point)) {
                continue;
            }
            auto const selected = character.index >= selection.begin && character.index < selection.end;
            auto const color = selected ? SELECTED_TEXT_COLOR : color_at(character.index);
            draw_glyph(canvas, *raster, character.code_point, to_pixels(text_x + character.x, pixel_scale), line_pixel_top, color.packed());
        }
    }
    if (knob_visible()) {
        fill_rounded_rectangle(canvas, knob_rectangle(), KNOB_WIDTH / 2.0, KNOB_COLOR);
    }
    needs_display = false;
    SDL_UpdateTexture(texture, nullptr, pixels.data(), output_width * static_cast<int>(sizeof(std::uint32_t)));
    SDL_RenderTexture(renderer, texture, nullptr, nullptr);
    SDL_RenderPresent(renderer);
}

ConsoleViewRectangle NativeConsoleWindowController::clip_rectangle() const {
    int width = CONTENT_WIDTH;
    int height = CONTENT_HEIGHT;
    if (native_window != nullptr) {
        SDL_GetWindowSize(native_window, &width, &height);
    }
    return {.x = SCROLL_VIEW_MARGIN + BORDER_WIDTH,
            .y = SCROLL_VIEW_MARGIN + BORDER_WIDTH,
            .width = std::max(0.0, static_cast<double>(width) - SCROLL_VIEW_MARGIN - 9.0 - 2.0 * BORDER_WIDTH),
            .height = std::max(0.0, static_cast<double>(height) - 2.0 * SCROLL_VIEW_MARGIN - 2.0 * BORDER_WIDTH)};
}

ConsoleViewRectangle NativeConsoleWindowController::knob_rectangle() const {
    auto const clip = clip_rectangle();
    auto const track_length = clip.height - 2.0 * KNOB_INSET;
    auto const length = std::min(track_length, std::max(18.0, track_length * clip.height / document_height()));
    auto const maximum = maximum_scroll_offset();
    auto const position = maximum > 0.0 ? (track_length - length) * scroll_offset / maximum : 0.0;
    return {.x = clip.x + clip.width - KNOB_INSET - KNOB_WIDTH, .y = clip.y + KNOB_INSET + position, .width = KNOB_WIDTH, .height = length};
}

bool NativeConsoleWindowController::knob_visible() const {
    return (pointer_inside || dragging_knob) && document_height() > clip_rectangle().height;
}

double NativeConsoleWindowController::document_height() const {
    return static_cast<double>(fragments.size()) * line_height;
}

double NativeConsoleWindowController::maximum_scroll_offset() const {
    return std::max(0.0, document_height() - clip_rectangle().height);
}

void NativeConsoleWindowController::scroll_to(double offset) {
    auto const clamped = std::clamp(offset, 0.0, maximum_scroll_offset());
    if (clamped == scroll_offset) {
        return;
    }
    scroll_offset = clamped;
    needs_display = true;
}

void NativeConsoleWindowController::select(ConsoleTextRange range) {
    selection = range;
    needs_display = true;
}

void NativeConsoleWindowController::update_font() {
    auto const pixel_size = static_cast<std::int32_t>(std::lround(FONT_SIZE * pixel_scale));
    if (pixel_size == font_pixel_size) {
        return;
    }
    auto const path = gui::bundled_font_path(gui::FontFamily::monospaced, false, false);
    if (open_file(path) == nullptr) {
        return;
    }
    font_pixel_size = pixel_size;
    font = gui::cached_font(fonts, path, pixel_size, 1, 1, 0);
    advances.clear();
    needs_layout = true;
    if (font == nullptr) {
        return;
    }
    line_height = std::round(static_cast<double>(font->line_spacing()) / pixel_scale);
}

void NativeConsoleWindowController::update_layout() {
    update_font();
    auto const width = std::max(0.0, clip_rectangle().width - 2.0 * LINE_FRAGMENT_PADDING);
    if (!needs_layout && width == layout_width) {
        return;
    }
    needs_layout = false;
    needs_display = true;
    layout_width = width;
    fragments.clear();
    std::size_t index = 0;
    auto ends_with_separator = true;
    while (index < text.size()) {
        auto const begin = index;
        auto break_position = begin;
        auto hard_break = false;
        double pen = 0.0;
        while (index < text.size()) {
            auto const code_point = code_point_at(text, index);
            if (is_paragraph_separator(code_point.value)) {
                index += code_point.units;
                if (code_point.value == '\r' && index < text.size() && text[index] == '\n') {
                    ++index;
                }
                hard_break = true;
                break;
            }
            auto const advance = advance_at(code_point.value, pen);
            if (is_breaking_space(code_point.value)) {
                pen += advance;
                index += code_point.units;
                break_position = index;
                continue;
            }
            if (index > begin && pen + advance > width) {
                if (break_position > begin) {
                    index = break_position;
                }
                break;
            }
            pen += advance;
            index += code_point.units;
            if (allows_break_after(code_point.value, text, index)) {
                break_position = index;
            }
        }
        fragments.push_back({.begin = begin, .end = index});
        ends_with_separator = hard_break;
    }
    if (ends_with_separator) {
        fragments.push_back({.begin = text.size(), .end = text.size()});
    }
}

double NativeConsoleWindowController::glyph_advance(std::uint32_t code_point) {
    if (auto const known = advances.find(code_point); known != advances.end()) {
        return known->second;
    }
    double advance = 0.0;
    if (auto const* const raster = font != nullptr ? font->as_raster_font() : nullptr; raster != nullptr) {
        gui::GlyphMetrics metrics;
        raster->reset_kerning();
        if (raster->glyph_metrics(code_point, &metrics)) {
            auto const pixels_advance = static_cast<double>(metrics.left_bearing + metrics.width + metrics.advance);
            advance = pixels_advance * FONT_SIZE / static_cast<double>(font_pixel_size);
        }
    }
    advances.emplace(code_point, advance);
    return advance;
}

double NativeConsoleWindowController::advance_at(std::uint32_t code_point, double pen) {
    if (code_point == '\t') {
        for (std::int32_t stop = 1; stop <= TAB_STOP_COUNT; ++stop) {
            auto const position = static_cast<double>(stop) * 28.0;
            if (position > pen) {
                return position - pen;
            }
        }
        return glyph_advance(' ');
    }
    if (is_invisible(code_point) && code_point != ' ') {
        return 0.0;
    }
    return glyph_advance(code_point);
}

std::vector<ConsoleCharacter> NativeConsoleWindowController::fragment_characters(ConsoleLineFragment const& fragment) {
    std::vector<ConsoleCharacter> characters;
    double pen = 0.0;
    for (auto index = fragment.begin; index < fragment.end;) {
        auto const code_point = code_point_at(text, index);
        auto const advance = advance_at(code_point.value, pen);
        characters.push_back({.index = index, .units = code_point.units, .code_point = code_point.value, .x = pen, .advance = advance});
        pen += advance;
        index += code_point.units;
    }
    return characters;
}

std::size_t NativeConsoleWindowController::fragment_index_at(std::size_t index) const {
    auto const found = std::upper_bound(fragments.begin(), fragments.end(), index,
                                        [](std::size_t position, ConsoleLineFragment const& fragment) { return position < fragment.begin; });
    if (found == fragments.begin()) {
        return 0;
    }
    return static_cast<std::size_t>(found - fragments.begin()) - 1;
}

std::size_t NativeConsoleWindowController::index_at(double x, double y) {
    update_layout();
    auto const clip = clip_rectangle();
    auto const row = std::floor((y - clip.y + scroll_offset) / line_height);
    if (row < 0.0 || fragments.empty()) {
        return 0;
    }
    if (row >= static_cast<double>(fragments.size())) {
        return text.size();
    }
    auto const& fragment = fragments[static_cast<std::size_t>(row)];
    auto const local = x - clip.x - LINE_FRAGMENT_PADDING;
    for (auto const& character : fragment_characters(fragment)) {
        if (is_paragraph_separator(character.code_point) || local < character.x + character.advance / 2.0) {
            return character.index;
        }
    }
    return fragment.end;
}

ConsoleTextColor NativeConsoleWindowController::color_at(std::size_t index) const {
    auto const found =
        std::upper_bound(runs.begin(), runs.end(), index, [](std::size_t position, ConsoleTextRun const& run) { return position < run.end; });
    if (found == runs.end()) {
        return DEFAULT_TEXT_COLOR;
    }
    return found->color;
}

void NativeConsoleWindowController::copy_selection() const {
    if (selection.end <= selection.begin) {
        return;
    }
    std::string copied;
    for (auto index = selection.begin; index < selection.end;) {
        auto const code_point = code_point_at(text, index);
        auto const value = is_high_surrogate_unit(static_cast<char16_t>(code_point.value)) ||
                                   is_low_surrogate_unit(static_cast<char16_t>(code_point.value))
                               ? REPLACEMENT_CHARACTER
                               : code_point.value;
        Utf8Encoding encoding;
        if (encoding.encode_code_point(value) != 0) {
            encoding.append_to(copied);
        }
        index += code_point.units;
    }
    SDL_SetClipboardText(copied.c_str());
}

bool NativeConsoleWindowController::process_event(SDL_Event const& event) {
    if (native_window == nullptr) {
        return false;
    }
    auto const identifier = SDL_GetWindowID(native_window);
    if (event.type >= SDL_EVENT_WINDOW_FIRST && event.type <= SDL_EVENT_WINDOW_LAST) {
        if (event.window.windowID != identifier) {
            return false;
        }
        process_window_event(event.window);
        return true;
    }
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
        if (event.motion.windowID != identifier) {
            return false;
        }
        process_mouse_motion(event.motion);
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.windowID != identifier) {
            return false;
        }
        process_mouse_button(event.button);
        return true;
    case SDL_EVENT_MOUSE_WHEEL:
        if (event.wheel.windowID != identifier) {
            return false;
        }
        update_layout();
        scroll_to(scroll_offset - static_cast<double>(event.wheel.y) * 10.0);
        display_if_needed();
        return true;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (event.key.windowID != identifier) {
            return false;
        }
        if (event.type == SDL_EVENT_KEY_DOWN) {
            process_key(event.key);
        }
        return true;
    case SDL_EVENT_TEXT_INPUT:
        return event.text.windowID == identifier;
    case SDL_EVENT_TEXT_EDITING:
        return event.edit.windowID == identifier;
    default:
        return false;
    }
}

void NativeConsoleWindowController::process_window_event(SDL_WindowEvent const& event) {
    switch (event.type) {
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        close();
        return;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        focused = true;
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        focused = false;
        break;
    case SDL_EVENT_WINDOW_MOUSE_ENTER:
        pointer_inside = true;
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        pointer_inside = false;
        break;
    case SDL_EVENT_WINDOW_SHOWN:
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
        break;
    default:
        return;
    }
    needs_display = true;
    display_if_needed();
}

void NativeConsoleWindowController::process_mouse_button(SDL_MouseButtonEvent const& event) {
    if (event.button != SDL_BUTTON_LEFT) {
        return;
    }
    auto const x = static_cast<double>(event.x);
    auto const y = static_cast<double>(event.y);
    if (!event.down) {
        selecting = false;
        dragging_knob = false;
        needs_display = true;
        display_if_needed();
        return;
    }
    update_layout();
    auto const clip = clip_rectangle();
    if (knob_visible() && x >= clip.x + clip.width - 15.0 && y >= clip.y && y < clip.y + clip.height) {
        auto const knob = knob_rectangle();
        if (y >= knob.y && y < knob.y + knob.height) {
            dragging_knob = true;
            knob_grab_offset = y - knob.y;
        } else {
            auto const page = clip.height - VERTICAL_PAGE_SCROLL;
            scroll_to(scroll_offset + (y < knob.y ? -page : page));
        }
        display_if_needed();
        return;
    }
    auto const index = index_at(x, y);
    selecting = event.clicks < 2;
    if (event.clicks >= 3) {
        auto begin = index;
        while (begin > 0 && !is_paragraph_separator(text[begin - 1])) {
            --begin;
        }
        auto end = index;
        while (end < text.size() && !is_paragraph_separator(text[end])) {
            ++end;
        }
        if (end < text.size()) {
            ++end;
        }
        selection_anchor = begin;
        select({.begin = begin, .end = end});
    } else if (event.clicks == 2 && !text.empty()) {
        auto const position = std::min(index, text.size() - 1);
        auto const kind = unit_class(text[position]);
        auto begin = position;
        auto end = position + 1;
        if (kind != CharacterClass::other) {
            while (begin > 0 && unit_class(text[begin - 1]) == kind) {
                --begin;
            }
            while (end < text.size() && unit_class(text[end]) == kind) {
                ++end;
            }
        }
        selection_anchor = begin;
        select({.begin = begin, .end = end});
    } else if ((SDL_GetModState() & SDL_KMOD_SHIFT) != 0) {
        selection_anchor = index < selection.begin ? selection.end : selection.begin;
        select({.begin = std::min(selection_anchor, index), .end = std::max(selection_anchor, index)});
    } else {
        selection_anchor = index;
        select({.begin = index, .end = index});
    }
    display_if_needed();
}

void NativeConsoleWindowController::process_mouse_motion(SDL_MouseMotionEvent const& event) {
    auto const x = static_cast<double>(event.x);
    auto const y = static_cast<double>(event.y);
    if (dragging_knob) {
        auto const clip = clip_rectangle();
        auto const travel = clip.height - 2.0 * KNOB_INSET - knob_rectangle().height;
        if (travel > 0.0) {
            scroll_to((y - knob_grab_offset - clip.y - KNOB_INSET) / travel * maximum_scroll_offset());
        }
        display_if_needed();
        return;
    }
    if (!selecting) {
        return;
    }
    auto const clip = clip_rectangle();
    if (y < clip.y) {
        scroll_to(scroll_offset - (clip.y - y));
    } else if (y > clip.y + clip.height) {
        scroll_to(scroll_offset + (y - clip.y - clip.height));
    }
    auto const index = index_at(x, y);
    select({.begin = std::min(selection_anchor, index), .end = std::max(selection_anchor, index)});
    display_if_needed();
}

void NativeConsoleWindowController::process_key(SDL_KeyboardEvent const& key) {
    auto const command = (key.mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) != 0;
    if (command && key.key == SDLK_C) {
        copy_selection();
        return;
    }
    if (command && key.key == SDLK_A) {
        selection_anchor = 0;
        select({.begin = 0, .end = text.size()});
        display_if_needed();
        return;
    }
    update_layout();
    auto const page = clip_rectangle().height - VERTICAL_PAGE_SCROLL;
    switch (key.key) {
    case SDLK_PAGEUP:
        scroll_to(scroll_offset - page);
        break;
    case SDLK_PAGEDOWN:
        scroll_to(scroll_offset + page);
        break;
    case SDLK_HOME:
        scroll_to(0.0);
        break;
    case SDLK_END:
        scroll_to(maximum_scroll_offset());
        break;
    default:
        return;
    }
    display_if_needed();
}
}
