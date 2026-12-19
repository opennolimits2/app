#include "engine/scene_lightmaps_chunk.hpp"

#include "engine/intern/memory_file.hpp"
#include "engine/light_map.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scene_model_chunks.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
SceneLightmapsChunk::SceneLightmapsChunk(Model* new_model) {
    model = IntrusivePointer<Model>::retained(new_model);
}

SceneLightmapsChunk::~SceneLightmapsChunk() = default;

std::uint32_t SceneLightmapsChunk::identifier() const {
    return LIGHTMAPS_IDENTIFIER;
}

namespace {
constexpr std::uint32_t LIGHTMAP_HEADER_COUNT = 4;

constexpr std::uint32_t LIGHTMAP_COPY_BLOCK_SIZE = 0x400;
}

void SceneLightmapsChunk::write(File* file) const {
    for (std::uint32_t position = 0; position != LIGHTMAP_HEADER_COUNT; ++position) {
        ChunkedFile::write_uint32(file, 0);
    }
    auto const lightmap_total = static_cast<std::int32_t>(model->lightmap_count());
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(lightmap_total));
    IntrusivePointer<RefObject> lightmap;
    for (std::int32_t index = 0; index < lightmap_total; ++index) {
        for (std::uint32_t position = 0; position != LIGHTMAP_HEADER_COUNT; ++position) {
            ChunkedFile::write_uint32(file, 0);
        }
        ChunkedFile::write_uint32(file, 1);
        lightmap = model->lightmap_reference(index);
        auto const memory_file = intern::create_memory_file(FilePath{}, 0, nullptr, false);
        static_cast<LightMap*>(lightmap.get())->save(memory_file.get());
        auto const size = memory_file->size();
        if (size >= UINT32_MAX) {
            throw_runtime_exception("file size too large");
        }
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(size));
        memory_file->open_for_reading();
        std::array<std::byte, LIGHTMAP_COPY_BLOCK_SIZE> buffer;
        for (auto remaining = static_cast<std::uint32_t>(size); remaining != 0;) {
            auto const block = remaining < LIGHTMAP_COPY_BLOCK_SIZE ? remaining : LIGHTMAP_COPY_BLOCK_SIZE;
            memory_file->read(buffer.data(), block, 1);
            file->write(buffer.data(), block, 1);
            remaining -= block;
        }
        memory_file->close();
    }
    for (std::uint32_t position = 0; position != LIGHTMAP_HEADER_COUNT; ++position) {
        ChunkedFile::write_uint32(file, 0);
    }
}

void SceneLightmapsChunk::read(File* file) {
    for (std::uint32_t position = 0; position != LIGHTMAP_HEADER_COUNT; ++position) {
        ChunkedFile::read_uint32(file);
    }
    auto const lightmap_total = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    for (std::int32_t index = 0; index < lightmap_total; ++index) {
        for (std::uint32_t position = 0; position != LIGHTMAP_HEADER_COUNT; ++position) {
            ChunkedFile::read_uint32(file);
        }
        auto const stored = ChunkedFile::read_uint32(file);
        auto const size = ChunkedFile::read_uint32(file);
        if (stored != 1) {
            ChunkedFile::skip(file, size);
            continue;
        }
        auto const memory_file = intern::create_memory_file(FilePath("dummy.png"), 0, nullptr, false);
        memory_file->open_for_writing();
        std::array<std::byte, LIGHTMAP_COPY_BLOCK_SIZE> buffer;
        for (auto remaining = size; remaining != 0;) {
            auto const block = remaining < LIGHTMAP_COPY_BLOCK_SIZE ? remaining : LIGHTMAP_COPY_BLOCK_SIZE;
            if (file->read(buffer.data(), block, 1) != 1) {
                ChunkedFile::throw_invalid_data("Cannot read lightmap");
            }
            memory_file->write(buffer.data(), block, 1);
            remaining -= block;
        }
        memory_file->close();
        IntrusivePointer<LightMap> const lightmap{new LightMap(memory_file.get())};
        model->add_lightmap(lightmap.get());
    }
    for (std::uint32_t position = 0; position != LIGHTMAP_HEADER_COUNT; ++position) {
        ChunkedFile::read_uint32(file);
    }
}
}
