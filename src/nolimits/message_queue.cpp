#include "nolimits/user_interface.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/texture_glyph_font.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/message_entry.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/poisson_disc_sampler.hpp"
#include "nolimits/queued_message_list.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t UNSET_DIMENSION = -1;

enum class ParseState {
    text,
    attributes,
    source,
    alternative,
    width,
    height,
    skipped_tag,
};
}

void MessageQueue::build_message_with_options(std::string* text, QueuedMessageList* list, std::shared_ptr<engine::gui::TextureGlyphFont>* shared,
                                              bool log_message) {
    std::string piece;
    std::string source;
    std::string alternative;
    std::string echo;
    auto state = ParseState::text;
    auto placeholder_echoed = false;
    auto width = UNSET_DIMENSION;
    auto height = UNSET_DIMENSION;
    char const* cursor = text->c_str();
    for (; *cursor != 0; ) {
        auto const character = *cursor;
        switch (state) {
        case ParseState::text: {
            if (character != '<') {
                piece.push_back(character);
                ++cursor;
                break;
            }
            if (!piece.empty()) {
                std::string flushed(piece.c_str());
                build_message(list, this, &flushed, shared);
                if (log_message) {
                    echo.append(piece.data(), piece.size());
                }
                piece.clear();
            }
            if (engine::starts_with(cursor, "<img ")) {
                source.clear();
                alternative.clear();
                cursor += 4;
                state = ParseState::attributes;
                width = UNSET_DIMENSION;
                height = UNSET_DIMENSION;
            } else {
                ++cursor;
                state = ParseState::skipped_tag;
            }
            break;
        }
        case ParseState::attributes: {
            if (character == '>') {
                if (log_message) {
                    if (!source.empty() && width >= 1 && height >= 1) {
                        if (alternative.empty()) {
                            echo.append("<img>");
                            placeholder_echoed = true;
                        } else {
                            echo.append(alternative.data(), alternative.size());
                        }
                        engine::JobState job;
                        list->build_image_message(this, &job, &source, width, height);
                    } else {
                        echo.append("<img>");
                        placeholder_echoed = true;
                    }
                }
                piece.clear();
                state = ParseState::text;
                ++cursor;
                break;
            }
            if (engine::starts_with(cursor, " src=\"")) {
                piece.clear();
                cursor += 6;
                source.clear();
                state = ParseState::source;
            } else if (engine::starts_with(cursor, " alt=\"")) {
                piece.clear();
                cursor += 6;
                alternative.clear();
                state = ParseState::alternative;
            } else if (engine::starts_with(cursor, " width=\"")) {
                cursor += 8;
                piece.clear();
                state = ParseState::width;
            } else if (engine::starts_with(cursor, " height=\"")) {
                cursor += 9;
                piece.clear();
                state = ParseState::height;
            } else {
                ++cursor;
            }
            break;
        }
        case ParseState::source: {
            if (character != '"') {
                piece.push_back(character);
            } else {
                source = piece;
                piece.clear();
                state = ParseState::attributes;
            }
            ++cursor;
            break;
        }
        case ParseState::alternative: {
            if (character != '"') {
                piece.push_back(character);
            } else {
                alternative = piece;
                piece.clear();
                state = ParseState::attributes;
            }
            ++cursor;
            break;
        }
        case ParseState::width: {
            if (character != '"') {
                piece.push_back(character);
            } else {
                if (!piece.empty()) {
                    width = std::atoi(piece.c_str());
                    piece.clear();
                }
                state = ParseState::attributes;
            }
            ++cursor;
            break;
        }
        case ParseState::height: {
            if (character != '"') {
                piece.push_back(character);
            } else {
                if (!piece.empty()) {
                    height = std::atoi(piece.c_str());
                    piece.clear();
                }
                state = ParseState::attributes;
            }
            ++cursor;
            break;
        }
        case ParseState::skipped_tag: {
            if (character == '>') {
                piece.clear();
                state = ParseState::text;
            }
            ++cursor;
            break;
        }
        }
    }
    if (state == ParseState::text && !piece.empty()) {
        build_message(list, this, &piece, shared);
        if (log_message) {
            echo.append(piece.data(), piece.size());
        }
    }
    if (!echo.empty() && !placeholder_echoed) {
        engine::log_leveled(engine::LogLevel::notice, "%s\n", echo.c_str());
    }
}

MessageQueue::~MessageQueue() {
    second_message_list.reset();
    first_message_list.reset();
    completed_messages.clear();
}

namespace {
void cut_at_line_break(std::string& text) {
    for (std::size_t index = 0; index < text.size(); ++index) {
        auto const character = static_cast<std::uint8_t>(text[index]);
        if (character == '\r' || character == '\n') {
            text.resize(index);
            return;
        }
    }
}
}

std::uint32_t MessageQueue::enqueue(MessageOptions const* options, std::string* text) {
    cut_at_line_break(*text);
    engine::trim(*text);
    if (first_message_list == nullptr) {
        first_message_list = std::make_unique<QueuedMessageList>();
    }
    drain_queued_messages(first_message_list.get(), &completed_messages);
    if (options->parses_tags) {
        build_message_with_options(text, first_message_list.get(), &first_shared, options->log_message);
    } else {
        if (options->log_message) {
            engine::log_leveled(engine::LogLevel::notice, "%s\n", text->c_str());
        }
        build_message(first_message_list.get(), this, text, &first_shared);
    }
    first_message_list->centered = options->centered;
    first_message_list->delay = static_cast<std::uint32_t>(options->duration);
    update_first_message_list(this);
    last_flush_time = static_cast<std::int32_t>(frame_start_milliseconds);
    auto const next_identifier = message_counter + 1;
    message_counter = next_identifier == 0 ? 1 : next_identifier;
    return message_counter;
}

namespace {
float arm_maximum(float first, float second) {
    if (first != first) {
        return first;
    }
    if (second != second) {
        return second;
    }
    return first > second ? first : second;
}
}

MessageQueue::MessageQueue() {
    first_shared = load_glyph_font("message", 0.0f);
    std::vector<engine::Vector2<float>> samples;
    generate_poisson_disc_samples(12, samples, 1.0f);
    std::copy_n(samples.begin(), outline_samples.size(), outline_samples.begin());
    if (auto const* font = first_shared.get(); font != nullptr) {
        auto const line_height = font->line_height;
        auto const zero_product = line_height * 0.0f;
        auto const factor = arm_maximum(line_height * 0.065f, 1.0f);
        for (std::size_t index = 0; index != 12; ++index) {
            outline_offsets[index].x = samples[index].x * factor + zero_product;
            outline_offsets[index].y = samples[index].y * factor + zero_product;
        }
    }
}
}
