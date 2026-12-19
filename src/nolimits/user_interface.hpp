#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_layout.hpp"
#include "engine/gui/gui_batches.hpp"
#include "engine/gui/gui_console_alert.hpp"
#include "engine/gui/gui_timer_callback.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/message_colors.hpp"
#include "nolimits/message_entry.hpp"
#include "nolimits/queued_message_list.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct JobState;
struct Renderer;
}

namespace engine::gui {
struct Window;
}

namespace nolimits {
struct MessageQueue;
enum class GuiTheme;

struct MessageOptions {
    std::int32_t duration = 0;
    bool centered = false;
    bool log_message = false;
    bool parses_tags = false;
};

struct MessageQueue {
    MessageColors colors{.text = 0xffffffff, .outline = 0xa7000000};
    std::array<engine::Vector2<float>, 12> outline_samples;
    std::array<engine::Vector2<float>, 12> outline_offsets;
    std::shared_ptr<engine::gui::TextureGlyphFont> first_shared;
    std::shared_ptr<engine::gui::TextureGlyphFont> second_shared;
    std::vector<std::unique_ptr<MessageEntry>> completed_messages;
    std::unique_ptr<QueuedMessageList> first_message_list;
    std::unique_ptr<QueuedMessageList> second_message_list;
    std::string pending_text;
    std::int32_t last_flush_time = 0;
    std::uint32_t message_counter = 0;
    std::int32_t status_identifier = 0;

    MessageQueue();
    MessageQueue(MessageQueue const&) = delete;
    MessageQueue& operator=(MessageQueue const&) = delete;
    ~MessageQueue();
    void update_second_message_list();
    void build_message_with_options(std::string* text, QueuedMessageList* list, std::shared_ptr<engine::gui::TextureGlyphFont>* shared,
                                    bool log_message);
    std::uint32_t enqueue(MessageOptions const* options, std::string* text);
};

struct ActionGlyph;

struct MainCommandQueue {
    std::unique_ptr<MessageQueue> messages;
    std::int32_t options_depth = 0;
    std::array<MessageOptions, 4> options;
    MainCommandQueue();
    std::uint32_t post_message(char const* text);
    std::uint32_t post_message_format(char const* format, ...);
    void push_message_options();
    void mark_pushed_message_options();
    void pop_message_options();
    std::string format_action_message(engine::FilePath const* path, std::string const* text) const;
    void post_glyph_hint(ActionGlyph const& glyph, char const* glyph_format, char const* fallback_message);
    void synchronize();
    static MainCommandQueue* instance();
    static std::unique_ptr<MainCommandQueue>& instance_owner();
};

float gui_scale_factor(engine::Renderer* renderer, bool head_mounted, bool stereo, std::uint8_t interface_scale, engine::gui::Size const* size);
std::string gui_theme_name(GuiTheme theme);
void update_status_window(std::uint32_t time);
void dismiss_main_message(MainCommandQueue* queue, std::uint32_t message);

engine::FilePath localization_directory();
std::uint8_t& dark_clear_color_requested_storage();
engine::gui::ConsoleAlert status_window_new_messages(engine::gui::Window* window);
inline engine::IntrusivePointer<engine::gui::GuiTimerCallback> status_timer_storage;
void update_native_console();
void save_and_release_browser_windows(engine::JobState& job);
void shutdown_user_interface();
void build_message(QueuedMessageList* list, MessageQueue* messages, std::string* text, std::shared_ptr<engine::gui::TextureGlyphFont>* shared);
void place_message_list(QueuedMessageList* list, engine::gui::Point const* origin, engine::Vector2<float> const* offsets);
std::shared_ptr<engine::gui::TextureGlyphFont> load_glyph_font(char const* name, float size);
void update_main_command_queue(MainCommandQueue* queue, std::uint32_t time);
void drain_queued_messages(QueuedMessageList* list, std::vector<std::unique_ptr<MessageEntry>>* completed_messages);
}
