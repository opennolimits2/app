#include "engine/text_file.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/csv_helper.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/material_shader.hpp"
#include "engine/system.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {

namespace {

constexpr std::size_t TEXT_CHUNK_SIZE = 0x1000;
constexpr std::int64_t MAXIMUM_TEXT_FILE_SIZE = 0x7ffffffe;

using TextChunk = std::array<char, TEXT_CHUNK_SIZE>;

std::int32_t read_text_chunk(File* file, TextChunk& chunk) {
    return static_cast<std::int32_t>(file->read(chunk.data(), 1, chunk.size()));
}

bool copy_text_chunks(File* file, char* buffer, std::size_t capacity, std::size_t& written, bool skip_carriage_returns) {
    TextChunk chunk;
    for (auto count = read_text_chunk(file, chunk); count != 0; count = read_text_chunk(file, chunk)) {
        for (std::int32_t index = 0; index < count; ++index) {
            auto const character = chunk[static_cast<std::size_t>(index)];
            if (skip_carriage_returns && character == '\r') {
                continue;
            }
            if (character == 0) {
                return true;
            }
            if (written >= capacity) {
                System::set_last_error("Buffer too small");
                return false;
            }
            buffer[written] = character;
            ++written;
        }
    }
    return true;
}

}

bool read_file_text(File* file, char* buffer, std::size_t capacity, std::size_t* length, bool skip_carriage_returns) {
    if (!file->open_for_reading()) {
        if (length != nullptr) {
            *length = 0;
        }
        return false;
    }
    std::size_t written = 0;
    auto const result = copy_text_chunks(file, buffer, capacity, written, skip_carriage_returns);
    file->close();
    if (length != nullptr) {
        *length = written;
    }
    return result;
}

bool load_text_file(JobState& job, FilePath const& path, std::string& text, bool skip_carriage_returns) {
    auto const file = job.open_file(path, false);
    if (file == nullptr) {
        return false;
    }
    auto const size = file->size();
    if (size >= MAXIMUM_TEXT_FILE_SIZE) {
        job.add_error("file too large");
        job.add_file_failure(path, false);
        return false;
    }
    auto const capacity = static_cast<std::size_t>(size) + 1;
    auto* const buffer = capacity == 0 ? nullptr : static_cast<char*>(allocate_aligned_memory(capacity));
    std::size_t length = 0;
    auto const result = read_file_text(file.get(), buffer, capacity, &length, skip_carriage_returns);
    if (result) {
        text.assign(buffer, length);
    } else {
        job.capture_system_error();
        job.add_file_failure(path, false);
    }
    if (buffer != nullptr) {
        free_aligned_memory(buffer);
    }
    return result;
}

bool write_text_file(JobState& job, FilePath const& path, char const* text) {
    auto const file = open_normal_file(path);
    if (file == nullptr) {
        return false;
    }
    auto const opened = file->open_for_writing();
    if (!opened) {
        job.capture_system_error();
        return opened;
    }
    file->write_text(text, false);
    file->close();
    return opened;
}

}
