#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/vector.hpp"
#include "nolimits/section.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::ChunkedFileChunkOwner;

struct NoLimits2SectionChunk : ChunkedFileChunk {
    struct BrakeChunk : ChunkedFileChunk {
        SectionSettings* settings = nullptr;

        std::uint32_t identifier() const override;
        void write(engine::File* file) const override;
        void read(engine::File* file) override;
    };

    struct TransportChunk : ChunkedFileChunk {
        SectionSettings* settings = nullptr;

        std::uint32_t identifier() const override;
        void write(engine::File* file) const override;
        void read(engine::File* file) override;
    };

    struct StationChunk : ChunkedFileChunk {
        struct ControlPanelObjectNameChunk : ChunkedFileChunk {
            SectionSettings* settings = nullptr;

            std::uint32_t identifier() const override;
            void write(engine::File* file) const override;
            void read(engine::File* file) override;
        };

        SectionSettings* settings = nullptr;

        std::uint32_t identifier() const override;
        void write(engine::File* file) const override;
        void read(engine::File* file) override;
        ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
        ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
    };

    struct LiftChunk : ChunkedFileChunk {
        SectionSettings* settings = nullptr;

        std::uint32_t identifier() const override;
        void write(engine::File* file) const override;
        void read(engine::File* file) override;
    };

    struct StorageChunk : ChunkedFileChunk {
        SectionSettings* settings = nullptr;

        std::uint32_t identifier() const override;
        void write(engine::File* file) const override;
        void read(engine::File* file) override;
    };

    SectionSettings settings;
    std::unique_ptr<ChunkedFileChunk> brake;
    std::unique_ptr<ChunkedFileChunk> transport;
    std::unique_ptr<ChunkedFileChunk> station;
    std::unique_ptr<ChunkedFileChunk> lift;
    std::unique_ptr<ChunkedFileChunk> storage;

    void assign_section(NLSection const& section);
    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;

private:
    template <typename Chunk>
    static ChunkedFileChunk* install_new_section_owned_chunk(std::unique_ptr<ChunkedFileChunk>& owner, SectionSettings* section_settings);
    template <typename Chunk>
    static ChunkedFileChunk* existing_or_new_section_owned_chunk(std::unique_ptr<ChunkedFileChunk>& owner, SectionSettings* section_settings);
};
}
