#include "engine/csv_helper.hpp"

#include "engine/file.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <ios>
#include <memory>
#include <new>
#include <sstream>
#include <string>

namespace engine {

namespace {

constexpr std::size_t NUMBER_TEXT_SIZE = 0x12;

char const* delimiter_message(char delimiter) {
    if (delimiter == ';') {
        return "Semicolon expected";
    }
    if (delimiter == ',') {
        return "Comma expected";
    }
    if (delimiter == '\t') {
        return "Tab expected";
    }
    return "Delimiter expected";
}

bool is_line_end(std::int32_t character) {
    return character == '\n' || character == '\r';
}

}

CSVHelper::CSVHelper(JobState* messages) : job_state(messages), good(true), delimiter('\t') {}

CSVHelper::~CSVHelper() {
    if (file != nullptr) {
        file->close();
    }
}

void CSVHelper::close() {
    if (file != nullptr) {
        file->close();
        file.reset();
        file_size = 0;
    }
    line = 0;
}

void CSVHelper::set_delimiter(char new_delimiter) {
    if (new_delimiter == delimiter) {
        return;
    }
    if (new_delimiter != '\t' && new_delimiter != ',') {
        log_leveled(LogLevel::warning, "%s\n", "Possible unsupported or untested delimiter char");
    }
    delimiter = new_delimiter;
}

bool CSVHelper::open_for_writing(File* opened_file, bool fatal) {
    close();
    if (opened_file == nullptr) {
        std::string message("File is nullptr");
        if (fatal) {
            throw_csv_helper_exception(message);
        }
        job_state->add_error(message.c_str());
        good = false;
        return good;
    }
    if (opened_file != file.get()) {
        file = IntrusivePointer<File>::retained(opened_file);
    }
    if (opened_file->open_for_writing()) {
        good = true;
        line = 0;
        return good;
    }
    std::string message("Cannot open file for writing: ");
    message.append(System::take_last_error());
    if (fatal) {
        throw_csv_helper_exception(message);
    }
    job_state->add_error(message.c_str());
    good = false;
    return good;
}

bool CSVHelper::open_for_reading(File* opened_file, bool fatal) {
    close();
    if (opened_file == nullptr) {
        std::string message("File is nullptr");
        if (fatal) {
            throw_csv_helper_exception(message);
        }
        job_state->add_error(message.c_str());
        good = false;
        return good;
    }
    if (opened_file != file.get()) {
        file = IntrusivePointer<File>::retained(opened_file);
    }
    if (opened_file->open_for_reading()) {
        good = true;
        line = 0;
        file_size = file->size();
        return good;
    }
    std::string message("Cannot open file for reading: ");
    message.append(System::take_last_error());
    if (fatal) {
        throw_csv_helper_exception(message);
    }
    job_state->add_error(message.c_str());
    good = false;
    return good;
}

std::string CSVHelper::error_prefix() const {
    std::string prefix;
    if (file == nullptr || !file->is_opened_for_reading()) {
        return prefix;
    }
    prefix.append("Line ");
    prefix.append(std::to_string(line + 1));
    prefix.append(": ");
    return prefix;
}

void CSVHelper::write_text(char const* text) {
    if (file == nullptr || !file->is_opened_for_writing()) {
        good = false;
        return;
    }
    for (auto const* character = text; *character != 0; ++character) {
        if (*character == '\n') {
            ++line;
        }
    }
    if (!file->write_text(text, false)) {
        good = false;
    }
}

void CSVHelper::write_delimiter() {
    std::array<char, 2> const text = {delimiter, 0};
    write_text(text.data());
}

void CSVHelper::write_double(double value, std::int32_t width, bool space_padded, std::int32_t precision) {
    ClassicLocaleScope const scope;
    if (width < 2) {
        std::string text;
        format_text(text, "%f", value);
        write_text(text.c_str());
        return;
    }
    std::stringstream stream;
    if (!space_padded) {
        stream.fill('0');
    }
    stream.width(static_cast<std::streamsize>(static_cast<std::uint32_t>(width)));
    if (precision != -1) {
        stream.setf(std::ios_base::fixed, std::ios_base::floatfield);
        stream.precision(precision);
    }
    stream << value;
    auto const text = stream.str();
    write_text(text.c_str());
}

void CSVHelper::write_int32(std::int32_t value, std::int32_t width, bool space_padded) {
    std::array<char, NUMBER_TEXT_SIZE> text{};
    if (width < 2) {
        std::snprintf(text.data(), text.size(), "%d", value);
    } else if (space_padded) {
        std::snprintf(text.data(), text.size(), "%*d", width, value);
    } else {
        std::snprintf(text.data(), text.size(), "%0*d", width, value);
    }
    write_text(text.data());
}

bool CSVHelper::read_delimiter(bool required) {
    auto const matched = good && file != nullptr && file->is_opened_for_reading() &&
                         file->read_character() == static_cast<std::int32_t>(delimiter);
    if (!matched) {
        good = false;
    }
    if (good) {
        return true;
    }
    if (!required) {
        return false;
    }
    throw_csv_helper_exception(error_prefix() + delimiter_message(delimiter));
}

bool CSVHelper::read_new_line(bool required, bool fatal) {
    auto ended = false;
    if (good && file != nullptr && file->is_opened_for_reading()) {
        auto const character = file->read_character();
        if (character == '\n') {
            ++line;
            auto const next = file->read_character();
            if (next != -1 && next != '\r') {
                file->unread_character();
            }
            ended = true;
        } else if (character == '\r' && file->read_character() == '\n') {
            ++line;
            ended = true;
        }
    }
    if (!ended) {
        good = false;
    }
    if (good || !required) {
        return good;
    }
    auto const message = error_prefix() + "New line expected";
    if (fatal) {
        throw_csv_helper_exception(message);
    }
    job_state->add_error(message.c_str());
    return good;
}

bool CSVHelper::read_token(std::string* token) {
    if (!good || file == nullptr || !file->is_opened_for_reading()) {
        return good;
    }
    if (token != nullptr) {
        token->clear();
    }
    while (true) {
        auto const character = file->read_character();
        if (character == static_cast<std::int32_t>(delimiter)) {
            file->unread_character();
            return good;
        }
        if (character == -1) {
            return good;
        }
        if (is_line_end(character)) {
            file->unread_character();
            return good;
        }
        if (token != nullptr) {
            token->push_back(static_cast<char>(character));
        }
        if (!good) {
            return good;
        }
    }
}

bool CSVHelper::read_int32(std::int32_t& value, bool required) {
    std::string token;
    read_token(&token);
    auto parsed = false;
    if (!token.empty() && is_integer(token.c_str())) {
        value = to_int32(token.c_str());
        parsed = good;
    } else {
        good = false;
    }
    if (!parsed && required) {
        throw_csv_helper_exception(error_prefix() + "integer number expected");
    }
    return parsed;
}

bool CSVHelper::read_double(double& value, bool required) {
    std::string token;
    if (read_token(&token)) {
        if (token.empty()) {
            good = false;
            if (required) {
                throw_csv_helper_exception(error_prefix() + "number expected");
            }
            return false;
        }
        value = to_double(token.c_str(), nullptr);
    }
    if (!good && required) {
        throw_csv_helper_exception(error_prefix() + "number expected");
    }
    return good;
}

bool CSVHelper::end_of_file() const {
    if (file == nullptr || !file->is_opened_for_reading()) {
        return false;
    }
    if (file->end_of_file()) {
        return true;
    }
    return file->tell() == file_size;
}

void CSVHelper::write_line(char const* text) {
    write_text(text);
    write_text("\r\n");
}

void CSVHelper::write_number(double value) {
    write_delimiter();
    write_double(value, 1, false, -1);
}

void CSVHelper::read_value(double& value) {
    read_delimiter(true);
    read_double(value, true);
}

bool CSVHelper::expect_cell(char const* expected, bool fatal) {
    if (file == nullptr || !file->is_opened_for_reading() || !good) {
        return false;
    }
    std::string token;
    if (read_token(&token) && token == expected) {
        return good;
    }
    auto message = error_prefix();
    message.append("Invalid cell found: '");
    message.append(token.data(), token.size());
    message.append("' expected: '");
    message.append(expected);
    message.append("'");
    if (fatal) {
        throw_csv_helper_exception(message);
    }
    add_job_warning_formatted(*job_state, "%s", message.c_str());
    return false;
}

CSVHelper::Exception::Exception(std::string const& text) : message(text) {
}

char const* CSVHelper::Exception::what() const noexcept {
    return message.c_str();
}

void throw_csv_helper_exception(std::string const& message) {
    throw CSVHelper::Exception(message);
}

}
