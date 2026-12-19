#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <istream>
#include <optional>
#include <ostream>
#include <streambuf>

namespace engine {

enum class FlexBufferStatus : std::int32_t {
    new_input = 0,
    normal = 1,
    end_of_file_pending = 2,
};

enum class FlexBufferResult : std::int32_t {
    continue_scan = 0,
    end_of_file = 1,
    last_match = 2,
};

struct FlexBufferState {
    std::streambuf* stream_buffer = nullptr;
    char* characters = nullptr;
    char* position = nullptr;
    std::int32_t size = 0;
    std::int32_t character_count = 0;
    std::int32_t owns_characters = 0;
    std::int32_t interactive = 0;
    std::int32_t at_line_start = 0;
    std::int32_t line = 0;
    std::int32_t column = 0;
    std::int32_t fill = 0;
    FlexBufferStatus status = FlexBufferStatus::new_input;
};

struct FlexTables {
    std::uint8_t const* equivalence_classes = nullptr;
    std::int16_t const* accept = nullptr;
    std::int16_t const* base = nullptr;
    std::int16_t const* check = nullptr;
    std::int16_t const* next = nullptr;
    std::int16_t const* default_state = nullptr;
    std::uint8_t const* meta = nullptr;
    std::int32_t const* rule_can_match_end_of_line = nullptr;
    std::int32_t jam_state = 0;
    std::int32_t first_template_state = 0;
    std::int32_t end_of_buffer_action = 0;
};

struct FlexLexer {
    char* text = nullptr;
    std::int32_t length = 0;
    std::int32_t line = 0;
    std::int32_t debug = 0;
    std::int32_t start_stack_pointer = 0;
    std::int32_t start_stack_depth = 0;
    std::int32_t* start_stack = nullptr;
    std::istream input;
    std::ostream output;
    char hold_character = 0;
    std::int32_t character_count = 0;
    char* character_pointer = nullptr;
    std::int32_t initialized = 0;
    std::int32_t start = 0;
    std::int32_t did_buffer_switch_on_end_of_file = 0;
    std::size_t buffer_stack_top = 0;
    std::size_t buffer_stack_capacity = 0;
    FlexBufferState** buffer_stack = nullptr;
    std::int32_t last_accepting_state = 0;
    char* last_accepting_position = nullptr;
    std::int32_t* state_buffer = nullptr;
    std::int32_t* state_pointer = nullptr;
    char* full_match = nullptr;
    std::int32_t* full_state = nullptr;
    std::int32_t full_lookahead = 0;
    std::int32_t lookahead = 0;
    std::int32_t looking_for_trail_begin = 0;
    std::int32_t more_flag = 0;
    std::int32_t more_length = 0;
    std::int32_t more_offset = 0;
    std::int32_t previous_more_offset = 0;

    FlexLexer(std::istream* source, std::ostream* target);
    virtual ~FlexLexer();
    FlexBufferState* current_buffer() const;
    void load_buffer_state();
    void ensure_buffer_stack();

    virtual void switch_to_buffer(FlexBufferState* buffer);
    virtual FlexBufferState* create_buffer_from(std::istream* stream, std::int32_t size);
    virtual FlexBufferState* create_buffer(std::istream& stream, std::int32_t size);
    virtual void delete_buffer(FlexBufferState* buffer);
    virtual void restart_from(std::istream* stream);
    virtual void restart(std::istream& stream);
    virtual std::int32_t scan();
    virtual void switch_streams_from(std::istream* new_input, std::ostream* new_output);
    virtual void switch_streams(std::istream& new_input, std::ostream& new_output);
    virtual std::int32_t wrap();
    virtual std::int32_t read_input(char* buffer, std::int32_t size);
    virtual void write_output(char const* buffer, std::int32_t size);
    virtual void report_lexer_error(char const* message);

    FlexBufferResult get_next_buffer();
    std::int32_t input_character();
    void unput_character(std::int32_t character, char* token_start);
    void skip_comment_until(std::int32_t first, std::int32_t second);
    void flush_buffer(FlexBufferState* buffer);
    void initialize_buffer(FlexBufferState* buffer, std::istream& stream);

    void record_accepting(FlexTables const& tables, std::int32_t state, char* cursor);
    std::int32_t next_state(FlexTables const& tables, std::int32_t state, std::uint8_t character_class) const;
    std::int32_t previous_state(FlexTables const& tables);
    std::int32_t try_nul_transition(FlexTables const& tables, std::int32_t state);
    void begin_token(char* token_start, char* cursor);
    void count_token_lines(FlexTables const& tables, std::int32_t action);

    template <typename Action>
    std::int32_t scan(FlexTables const& tables, Action&& action);
};

template <typename Base>
struct ScannerBase : Base {
    using Base::Base;
};

inline constexpr std::int32_t FLEX_BUFFER_SIZE = 0x4000;
inline constexpr std::int32_t FLEX_READ_SIZE = 0x2000;

template <typename Action>
std::int32_t FlexLexer::scan(FlexTables const& tables, Action&& action) {
    if (initialized == 0) {
        initialized = 1;
        if (start == 0) {
            start = 1;
        }
        if (!input) {
            input.rdbuf(std::cin.rdbuf());
        }
        if (!output) {
            output.rdbuf(std::cout.rdbuf());
        }
        if (current_buffer() == nullptr) {
            ensure_buffer_stack();
            buffer_stack[buffer_stack_top] = create_buffer(input, FLEX_BUFFER_SIZE);
        }
        load_buffer_state();
    }
    enum class Step : std::uint8_t {
        match,
        find_action,
        do_action,
    };
    for (;;) {
        auto* cursor = character_pointer;
        *cursor = hold_character;
        auto* token_start = cursor;
        auto state = start;
        auto step = Step::match;
        auto act = 0;
        auto next_token = false;
        while (!next_token) {
            if (step == Step::match) {
                do {
                    auto const character_class = tables.equivalence_classes[static_cast<std::uint8_t>(*cursor)];
                    record_accepting(tables, state, cursor);
                    state = next_state(tables, state, character_class);
                    ++cursor;
                } while (state != tables.jam_state);
                cursor = last_accepting_position;
                state = last_accepting_state;
                step = Step::find_action;
            }
            if (step == Step::find_action) {
                act = tables.accept[state];
                begin_token(token_start, cursor);
                count_token_lines(tables, act);
            }
            step = Step::do_action;
            if (act == 0) {
                *cursor = hold_character;
                cursor = last_accepting_position;
                state = last_accepting_state;
                step = Step::find_action;
                continue;
            }
            if (act != tables.end_of_buffer_action) {
                if (auto const token = action(act)) {
                    return *token;
                }
                next_token = true;
                continue;
            }
            auto const matched = static_cast<std::int32_t>(cursor - text) - 1;
            *cursor = hold_character;
            if (auto* buffer = current_buffer(); buffer->status == FlexBufferStatus::new_input) {
                character_count = buffer->character_count;
                buffer->stream_buffer = input.rdbuf();
                buffer->status = FlexBufferStatus::normal;
            }
            if (character_pointer <= &current_buffer()->characters[character_count]) {
                character_pointer = text + matched;
                state = previous_state(tables);
                auto const nul_state = try_nul_transition(tables, state);
                token_start = text;
                if (nul_state != 0) {
                    cursor = ++character_pointer;
                    state = nul_state;
                    step = Step::match;
                    continue;
                }
                cursor = last_accepting_position;
                state = last_accepting_state;
                step = Step::find_action;
                continue;
            }
            auto const result = get_next_buffer();
            if (result == FlexBufferResult::end_of_file) {
                did_buffer_switch_on_end_of_file = 0;
                if (wrap() != 0) {
                    character_pointer = text;
                    act = tables.end_of_buffer_action + (start - 1) / 2 + 1;
                    continue;
                }
                if (did_buffer_switch_on_end_of_file == 0) {
                    restart(input);
                }
                next_token = true;
                continue;
            }
            if (result == FlexBufferResult::continue_scan) {
                character_pointer = text + matched;
                state = previous_state(tables);
                cursor = character_pointer;
                token_start = text;
                step = Step::match;
                continue;
            }
            if (result == FlexBufferResult::last_match) {
                character_pointer = &current_buffer()->characters[character_count];
                state = previous_state(tables);
                cursor = character_pointer;
                token_start = text;
                step = Step::find_action;
                continue;
            }
            next_token = true;
        }
    }
}

}
