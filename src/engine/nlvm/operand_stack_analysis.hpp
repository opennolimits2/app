#pragma once

#include "engine/nlvm/class_file.hpp"
#include "engine/nlvm/final_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::nlvm {
struct OperandStackAnalysis {
    ClassFile* class_file;
    std::vector<FinalCommand>* commands;
    std::int32_t command_count;
    std::int32_t cursor;
    std::int32_t stack_words;
    std::int32_t max_stack_words;
    std::int32_t max_local_words;
    bool progress;

    void run();
    void mark_next_command();
    void pop_word();
    void mark_label(std::int32_t label);
    std::int32_t compute_max_local_words(bool has_unreached_tail, bool skip_scan);
    [[noreturn]] void fail(char const* text) const;
    void process_command(FinalCommand const& command);

private:
    [[noreturn]] static void invalid_stack_found(std::int32_t found);
    static std::int32_t checked_local_word(std::int32_t index);
    static std::int32_t checked_local_double_word(std::int32_t index);
    static void require_stack_above(std::int32_t stack, std::int32_t minimum);
    void note_peak(std::int32_t words);
    void note_locals(std::int32_t words);
    void set_stack(std::int32_t words);
    void set_stack_and_peak(std::int32_t words);
    void push_words(std::int32_t stack, std::int32_t words);
    void pop_words(std::int32_t stack, std::int32_t words);
    void process_lookup_switch(FinalCommand const& command, std::int32_t stack);
    void process_table_switch(FinalCommand const& command, std::int32_t stack);
    void process_invoke(FinalCommand const& command, std::int32_t stack);
    void process_return(std::int32_t stack, std::int32_t words);
    void process_native_internal(FinalCommand const& command, std::int32_t stack);
    void process_local_load(std::int32_t stack, std::int32_t words, std::int32_t pushed);
    void process_local_store(std::int32_t stack, std::int32_t words, std::int32_t popped);
};
}
