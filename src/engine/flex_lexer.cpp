#include "engine/flex_lexer.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>

namespace engine {
namespace {
constexpr std::size_t BUFFER_STACK_GROWTH = 8;
}

FlexBufferState* FlexLexer::current_buffer() const {
    if (buffer_stack == nullptr) {
        return nullptr;
    }
    return buffer_stack[buffer_stack_top];
}

void FlexLexer::load_buffer_state() {
    auto* buffer = buffer_stack[buffer_stack_top];
    character_count = buffer->character_count;
    text = character_pointer = buffer->position;
    input.rdbuf(buffer_stack[buffer_stack_top]->stream_buffer);
    hold_character = *character_pointer;
}

void FlexLexer::ensure_buffer_stack() {
    if (buffer_stack == nullptr) {
        buffer_stack = static_cast<FlexBufferState**>(std::malloc(sizeof(FlexBufferState*)));
        if (buffer_stack == nullptr) {
            report_lexer_error("out of dynamic memory in yyensure_buffer_stack()");
        }
        buffer_stack[0] = nullptr;
        buffer_stack_capacity = 1;
        buffer_stack_top = 0;
        return;
    }
    if (buffer_stack_top < buffer_stack_capacity - 1) {
        return;
    }
    auto const capacity = buffer_stack_capacity + BUFFER_STACK_GROWTH;
    buffer_stack = static_cast<FlexBufferState**>(std::realloc(buffer_stack, capacity * sizeof(FlexBufferState*)));
    if (buffer_stack == nullptr) {
        report_lexer_error("out of dynamic memory in yyensure_buffer_stack()");
    }
    std::memset(buffer_stack + buffer_stack_capacity, 0, BUFFER_STACK_GROWTH * sizeof(FlexBufferState*));
    buffer_stack_capacity = capacity;
}

FlexBufferResult FlexLexer::get_next_buffer() {
    auto* destination = current_buffer()->characters;
    auto* source = text;
    if (character_pointer > &current_buffer()->characters[character_count + 1]) {
        report_lexer_error("fatal flex scanner internal error--end of buffer missed");
    }
    if (current_buffer()->fill == 0) {
        if (character_pointer - text == 1) {
            return FlexBufferResult::end_of_file;
        }
        return FlexBufferResult::last_match;
    }
    auto const move_count = static_cast<std::int32_t>(character_pointer - text - 1);
    for (auto index = 0; index < move_count; ++index) {
        *destination++ = *source++;
    }
    if (current_buffer()->status == FlexBufferStatus::end_of_file_pending) {
        current_buffer()->character_count = character_count = 0;
    } else {
        auto read_count = current_buffer()->size - move_count - 1;
        while (read_count <= 0) {
            auto* buffer = current_buffer();
            auto const pointer_offset = static_cast<std::int32_t>(character_pointer - buffer->characters);
            if (buffer->owns_characters != 0) {
                auto const grown = buffer->size * 2;
                if (grown <= 0) {
                    buffer->size += buffer->size / 8;
                } else {
                    buffer->size *= 2;
                }
                buffer->characters = static_cast<char*>(std::realloc(buffer->characters, static_cast<std::size_t>(buffer->size + 2)));
            } else {
                buffer->characters = nullptr;
            }
            if (buffer->characters == nullptr) {
                report_lexer_error("fatal error - scanner input buffer overflow");
            }
            character_pointer = &buffer->characters[pointer_offset];
            read_count = current_buffer()->size - move_count - 1;
        }
        if (read_count > FLEX_READ_SIZE) {
            read_count = FLEX_READ_SIZE;
        }
        character_count = read_input(&current_buffer()->characters[move_count], read_count);
        if (character_count < 0) {
            report_lexer_error("input in flex scanner failed");
        }
        current_buffer()->character_count = character_count;
    }
    auto result = FlexBufferResult::continue_scan;
    if (character_count == 0) {
        if (move_count == 0) {
            result = FlexBufferResult::end_of_file;
            restart(input);
        } else {
            result = FlexBufferResult::last_match;
            current_buffer()->status = FlexBufferStatus::end_of_file_pending;
        }
    }
    if (character_count + move_count > current_buffer()->size) {
        auto const grown = character_count + move_count + (character_count >> 1);
        current_buffer()->characters = static_cast<char*>(std::realloc(current_buffer()->characters, static_cast<std::size_t>(grown)));
        if (current_buffer()->characters == nullptr) {
            report_lexer_error("out of dynamic memory in yy_get_next_buffer()");
        }
        current_buffer()->size = grown - 2;
    }
    character_count += move_count;
    current_buffer()->characters[character_count] = 0;
    current_buffer()->characters[character_count + 1] = 0;
    text = &current_buffer()->characters[0];
    return result;
}

std::int32_t FlexLexer::input_character() {
    for (;;) {
        *character_pointer = hold_character;
        if (*character_pointer != 0) {
            break;
        }
        if (character_pointer < &current_buffer()->characters[character_count]) {
            *character_pointer = 0;
            break;
        }
        auto const offset = static_cast<std::int32_t>(character_pointer - text);
        ++character_pointer;
        auto const result = get_next_buffer();
        if (result == FlexBufferResult::continue_scan) {
            character_pointer = text + offset;
            break;
        }
        if (result != FlexBufferResult::last_match && result != FlexBufferResult::end_of_file) {
            break;
        }
        if (result == FlexBufferResult::last_match) {
            restart(input);
        }
        if (wrap() != 0) {
            return 0;
        }
        if (did_buffer_switch_on_end_of_file == 0) {
            restart(input);
        }
    }
    auto const character = static_cast<std::int32_t>(static_cast<unsigned char>(*character_pointer));
    *character_pointer = 0;
    hold_character = *++character_pointer;
    if (character == '\n') {
        ++line;
    }
    return character;
}

void FlexLexer::unput_character(std::int32_t character, char* token_start) {
    auto* cursor = character_pointer;
    *cursor = hold_character;
    if (cursor < current_buffer()->characters + 2) {
        auto const move_count = character_count + 2;
        auto* destination = &current_buffer()->characters[current_buffer()->size + 2];
        auto* source = &current_buffer()->characters[move_count];
        while (source > current_buffer()->characters) {
            *--destination = *--source;
        }
        cursor += static_cast<std::int32_t>(destination - source);
        token_start += static_cast<std::int32_t>(destination - source);
        current_buffer()->character_count = character_count = current_buffer()->size;
        if (cursor < current_buffer()->characters + 2) {
            report_lexer_error("flex scanner push-back overflow");
        }
    }
    *--cursor = static_cast<char>(character);
    if (character == '\n') {
        --line;
    }
    text = token_start;
    hold_character = *cursor;
    character_pointer = cursor;
}

void FlexLexer::skip_comment_until(std::int32_t first, std::int32_t second) {
    for (;;) {
        auto const character = input_character();
        if (character != first) {
            if (character == 0) {
                unput_character(0, text);
                return;
            }
            continue;
        }
        if (first == 0) {
            unput_character(0, text);
            return;
        }
        auto const following = input_character();
        auto const readable = static_cast<std::uint32_t>(following + 1) > 1;
        if (readable) {
            if (following == second) {
                return;
            }
            continue;
        }
        unput_character(following, text);
        return;
    }
}

void FlexLexer::restart(std::istream& stream) {
    if (current_buffer() == nullptr) {
        ensure_buffer_stack();
        buffer_stack[buffer_stack_top] = create_buffer(input, FLEX_BUFFER_SIZE);
    }
    initialize_buffer(current_buffer(), stream);
    load_buffer_state();
}

void FlexLexer::switch_streams(std::istream& new_input, std::ostream& new_output) {
    delete_buffer(current_buffer());
    auto* const buffer = create_buffer(new_input, FLEX_BUFFER_SIZE);
    switch_to_buffer(buffer);
    output.rdbuf(new_output.rdbuf());
}

void FlexLexer::switch_streams_from(std::istream* new_input, std::ostream* new_output) {
    auto* const input_target = new_input != nullptr ? new_input : &input;
    auto* const output_target = new_output != nullptr ? new_output : &output;
    switch_streams(*input_target, *output_target);
}

FlexLexer::~FlexLexer() {
    delete[] state_buffer;
    std::free(start_stack);
    delete_buffer(current_buffer());
    std::free(buffer_stack);
}

FlexLexer::FlexLexer(std::istream* source, std::ostream* target)
    : input((source != nullptr ? source : &std::cin)->rdbuf()), output((target != nullptr ? target : &std::cout)->rdbuf()) {
    character_pointer = nullptr;
    initialized = 0;
    start = 0;
    did_buffer_switch_on_end_of_file = 0;
    line = 1;
    debug = 0;
    start_stack_pointer = 0;
    start_stack_depth = 0;
    start_stack = nullptr;
    state_buffer = nullptr;
    buffer_stack_capacity = 0;
    buffer_stack = nullptr;
    buffer_stack_top = 0;
    looking_for_trail_begin = 0;
    more_flag = 0;
    more_length = 0;
    more_offset = 0;
    previous_more_offset = 0;
}

void FlexLexer::restart_from(std::istream* stream) {
    if (stream == nullptr) {
        stream = &input;
    }
    restart(*stream);
}

void FlexLexer::flush_buffer(FlexBufferState* buffer) {
    if (buffer == nullptr) {
        return;
    }
    buffer->character_count = 0;
    buffer->characters[0] = 0;
    buffer->characters[1] = 0;
    buffer->position = &buffer->characters[0];
    buffer->at_line_start = 1;
    buffer->status = FlexBufferStatus::new_input;
    if (buffer == current_buffer()) {
        load_buffer_state();
    }
}

void FlexLexer::initialize_buffer(FlexBufferState* buffer, std::istream& stream) {
    auto const saved_error = errno;
    flush_buffer(buffer);
    buffer->stream_buffer = stream.rdbuf();
    buffer->fill = 1;
    if (buffer != current_buffer()) {
        buffer->line = 1;
        buffer->column = 0;
    }
    buffer->interactive = 0;
    errno = saved_error;
}

FlexBufferState* FlexLexer::create_buffer(std::istream& stream, std::int32_t size) {
    auto* buffer = static_cast<FlexBufferState*>(std::malloc(sizeof(FlexBufferState)));
    if (buffer == nullptr) {
        report_lexer_error("out of dynamic memory in yy_create_buffer()");
    }
    buffer->size = size;
    buffer->characters = static_cast<char*>(std::malloc(static_cast<std::size_t>(buffer->size + 2)));
    if (buffer->characters == nullptr) {
        report_lexer_error("out of dynamic memory in yy_create_buffer()");
    }
    buffer->owns_characters = 1;
    initialize_buffer(buffer, stream);
    return buffer;
}

FlexBufferState* FlexLexer::create_buffer_from(std::istream* stream, std::int32_t size) {
    return create_buffer(*stream, size);
}

void FlexLexer::delete_buffer(FlexBufferState* buffer) {
    if (buffer == nullptr) {
        return;
    }
    if (buffer == current_buffer()) {
        buffer_stack[buffer_stack_top] = nullptr;
    }
    if (buffer->owns_characters != 0) {
        std::free(buffer->characters);
    }
    std::free(buffer);
}

void FlexLexer::switch_to_buffer(FlexBufferState* buffer) {
    ensure_buffer_stack();
    if (current_buffer() == buffer) {
        return;
    }
    if (current_buffer() != nullptr) {
        *character_pointer = hold_character;
        current_buffer()->position = character_pointer;
        current_buffer()->character_count = character_count;
    }
    buffer_stack[buffer_stack_top] = buffer;
    load_buffer_state();
    did_buffer_switch_on_end_of_file = 1;
}

std::int32_t FlexLexer::wrap() {
    return 1;
}

std::int32_t FlexLexer::scan() {
    report_lexer_error("yyFlexLexer::yylex invoked but %option yyclass used");
    return 0;
}

std::int32_t FlexLexer::read_input(char* buffer, std::int32_t size) {
    if (input.eof() || input.fail()) {
        return 0;
    }
    input.read(buffer, size);
    if (input.bad()) {
        return -1;
    }
    return static_cast<std::int32_t>(input.gcount());
}

void FlexLexer::write_output(char const* buffer, std::int32_t size) {
    output.write(buffer, size);
}

void FlexLexer::report_lexer_error(char const* message) {
    std::cerr << message << std::endl;
    std::exit(2);
}

void FlexLexer::record_accepting(FlexTables const& tables, std::int32_t state, char* cursor) {
    if (tables.accept[state] != 0) {
        last_accepting_state = state;
        last_accepting_position = cursor;
    }
}

std::int32_t FlexLexer::next_state(FlexTables const& tables, std::int32_t state, std::uint8_t character_class) const {
    while (tables.check[tables.base[state] + character_class] != state) {
        state = tables.default_state[state];
        if (state >= tables.first_template_state) {
            character_class = tables.meta[character_class];
        }
    }
    return tables.next[tables.base[state] + character_class];
}

std::int32_t FlexLexer::previous_state(FlexTables const& tables) {
    auto state = start;
    for (auto* cursor = text; cursor < character_pointer; ++cursor) {
        std::uint8_t const character_class = *cursor != 0 ? tables.equivalence_classes[static_cast<std::uint8_t>(*cursor)] : 1;
        record_accepting(tables, state, cursor);
        state = next_state(tables, state, character_class);
    }
    return state;
}

std::int32_t FlexLexer::try_nul_transition(FlexTables const& tables, std::int32_t state) {
    record_accepting(tables, state, character_pointer);
    state = next_state(tables, state, 1);
    if (state == tables.jam_state) {
        return 0;
    }
    return state;
}

void FlexLexer::begin_token(char* token_start, char* cursor) {
    text = token_start;
    length = static_cast<std::int32_t>(cursor - token_start);
    hold_character = *cursor;
    *cursor = 0;
    character_pointer = cursor;
}

void FlexLexer::count_token_lines(FlexTables const& tables, std::int32_t action) {
    if (action == tables.end_of_buffer_action || tables.rule_can_match_end_of_line[action] == 0) {
        return;
    }
    for (auto index = 0; index < length; ++index) {
        if (text[index] == '\n') {
            ++line;
        }
    }
}
}
