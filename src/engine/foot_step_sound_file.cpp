#include "engine/foot_step_sound_file.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/foot_step_sound_setup.hpp"
#include "engine/md5.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr std::size_t DIGEST_CHUNK_SIZE = 0x1000;

constexpr std::int64_t COMPARISON_CHUNK_SIZE = 0x4000;
}

void FootStepSoundFile::copy_identity(FootStepSoundFile const& source) {
    path.assign(source.path);
    size = source.size;
    digest = source.digest;
}

void FootStepSoundFile::resolve(FilePath const* source) {
    path.assign(*source);
    to_lower(path.text);
    auto file = open_file(path);
    if (file == nullptr) {
        return;
    }
    path.assign(file->path());
    to_lower(path.text);
}

bool FootStepSoundFile::file_md5(File* file, Md5Digest& digest) {
    if (!file->open_for_reading()) {
        return false;
    }
    Md5State state;
    state.initialize();
    std::array<std::uint8_t, DIGEST_CHUNK_SIZE> buffer;
    std::int64_t total = 0;
    auto count = static_cast<std::int32_t>(file->read(buffer.data(), 1, buffer.size()));
    while (count != 0) {
        state.append(buffer.data(), count);
        total += count;
        count = static_cast<std::int32_t>(file->read(buffer.data(), 1, buffer.size()));
    }
    state.finish(&digest);
    file->close();
    return total == file->size();
}

bool FootStepSoundFile::compare_file_contents(File* first, File* second) {
    if (first == second) {
        return true;
    }
    if (first == nullptr) {
        return false;
    }
    if (second == nullptr) {
        return false;
    }
    auto const size = first->size();
    if (second->size() != size) {
        return false;
    }
    if (first->open_for_reading() && second->open_for_reading() && size != 0) {
        std::array<std::uint8_t, COMPARISON_CHUNK_SIZE> first_chunk;
        std::array<std::uint8_t, COMPARISON_CHUNK_SIZE> second_chunk;
        auto remaining = size;
        while (remaining != 0) {
            auto const chunk = remaining < COMPARISON_CHUNK_SIZE ? remaining : COMPARISON_CHUNK_SIZE;
            auto const first_count = first->read(first_chunk.data(), static_cast<std::size_t>(chunk), 1);
            auto const second_count = second->read(second_chunk.data(), static_cast<std::size_t>(chunk), 1);
            if (first_count != 1 || second_count != 1) {
                return false;
            }
            if (first_chunk[0] != second_chunk[0]) {
                break;
            }
            remaining -= chunk;
        }
    }
    first->close();
    second->close();
    return true;
}

void FootStepSoundFile::measure() {
    size = 0;
    digest = {};
    auto file = open_file(path);
    if (file == nullptr) {
        return;
    }
    size = static_cast<std::uint64_t>(file->size());
    if (!file_md5(file.get(), digest)) {
        digest = {};
    }
}

bool FootStepSoundFile::same_file_as(FootStepSoundFile const& other) const {
    if (path.text.empty() && other.path.text.empty()) {
        return true;
    }
    if (path.text.empty()) {
        return false;
    }
    if (other.path.text.empty()) {
        return false;
    }
    if (path.compare_case_insensitive(other.path) == 0) {
        return true;
    }
    if (size != other.size) {
        return false;
    }
    if (!std::equal(digest.data(), digest.data() + 16, other.digest.data())) {
        return false;
    }
    auto first = open_file(path);
    if (first == nullptr) {
        return false;
    }
    auto second = open_file(other.path);
    if (second == nullptr) {
        return false;
    }
    return compare_file_contents(first.get(), second.get());
}
}
