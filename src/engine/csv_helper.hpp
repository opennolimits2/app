#pragma once

#include "engine/file.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>

namespace engine {
struct File;
struct JobState;

struct CSVHelper {
    struct Exception : std::exception {
        explicit Exception(std::string const& text);
        char const* what() const noexcept override;

        std::string message;
    };

    JobState* job_state = nullptr;
    IntrusivePointer<File> file;
    std::int64_t file_size = 0;
    std::int32_t line = 0;
    bool good = false;
    char delimiter = 0;

    explicit CSVHelper(JobState* messages);
    CSVHelper(CSVHelper const&) = delete;
    CSVHelper& operator=(CSVHelper const&) = delete;
    ~CSVHelper();
    void close();
    void set_delimiter(char new_delimiter);
    bool open_for_writing(File* opened_file, bool fatal);
    bool open_for_reading(File* opened_file, bool fatal);
    std::string error_prefix() const;
    void write_text(char const* text);
    void write_delimiter();
    void write_double(double value, std::int32_t width, bool space_padded, std::int32_t precision);
    void write_int32(std::int32_t value, std::int32_t width, bool space_padded);
    bool read_delimiter(bool required);
    bool read_new_line(bool required, bool fatal);
    bool read_token(std::string* token);
    bool read_int32(std::int32_t& value, bool required);
    bool read_double(double& value, bool required);
    bool end_of_file() const;
    bool expect_cell(char const* expected, bool fatal);
    void write_line(char const* text);
    void write_number(double value);
    void read_value(double& value);
};

[[noreturn]] void throw_csv_helper_exception(std::string const& message);
}
