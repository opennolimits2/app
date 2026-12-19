#include "nolimits/no_limits2_park_file.hpp"

#include "nolimits/no_limits2_coaster_chunk.hpp"
#include "nolimits/no_limits2_info_chunk.hpp"
#include "nolimits/no_limits2_new_new_terrain_chunk.hpp"
#include "nolimits/no_limits2_overlay_chunk.hpp"
#include "nolimits/no_limits2_path_chunk.hpp"
#include "nolimits/no_limits2_path_string_table_chunk.hpp"
#include "nolimits/no_limits2_scenery_chunk.hpp"
#include "nolimits/no_limits2_used_packs_chunk.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;

char const incomplete_file_message[] = "Incomplete file";
}

std::uint32_t NoLimits2ParkFile::identifier() const {
    return chunk_identifier("NL2P");
}

ChunkedFileChunk* NoLimits2ParkFile::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    for (auto* candidate : {info.get(), used_packs.get()}) {
        if (candidate == nullptr) {
            continue;
        }
        if (index == 0) {
            return candidate;
        }
        --index;
    }
    auto const coaster_count = checked_count(coasters.size(), MAXIMUM_TABLE_ENTRY_COUNT);
    if (index < coaster_count) {
        return coasters[index].get();
    }
    index -= coaster_count;
    auto const overlay_count = checked_count(overlays.size(), MAXIMUM_TABLE_ENTRY_COUNT);
    if (index < overlay_count) {
        return overlays[index].get();
    }
    index -= overlay_count;
    for (auto* candidate : {terrain.get(), scenery.get(), path_string_table.get()}) {
        if (candidate == nullptr) {
            continue;
        }
        if (index == 0) {
            return candidate;
        }
        --index;
    }
    auto const path_count = checked_count(paths.size(), MAXIMUM_TABLE_ENTRY_COUNT);
    if (index < path_count) {
        return paths[index].get();
    }
    return nullptr;
}

void NoLimits2ParkFile::read_finished(File*) {
    if (info_only) {
        if (info == nullptr) {
            ChunkedFile::throw_invalid_data(incomplete_file_message);
        }
        return;
    }
    if (info == nullptr || scenery == nullptr) {
        ChunkedFile::throw_invalid_data(incomplete_file_message);
    }
}

NoLimits2ParkFile::NoLimits2ParkFile(bool only_info) {
    version = {.major_version = 2, .minor_version = 0, .revision = 5, .build = 2};
    info_only = only_info;
}

ChunkedFileChunk* NoLimits2ParkFile::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    if (sub_identifier != chunk_identifier("INFO") && info_only) {
        return nullptr;
    }
    switch (sub_identifier) {
    case chunk_identifier("COAS"):
        return coasters.emplace_back(std::make_unique<NoLimits2CoasterChunk>()).get();
    case chunk_identifier("INFO"):
        if (info != nullptr) {
            return nullptr;
        }
        info = std::make_unique<NoLimits2InfoChunk>();
        return info.get();
    case chunk_identifier("OVLY"):
        return overlays.emplace_back(std::make_unique<NoLimits2OverlayChunk>()).get();
    case chunk_identifier("PTH1"):
        return paths.emplace_back(std::make_unique<NoLimits2PathChunk>()).get();
    case chunk_identifier("PTHT"):
        if (path_string_table != nullptr) {
            return nullptr;
        }
        path_string_table = std::make_unique<NoLimits2PathStringTableChunk>();
        return path_string_table.get();
    case chunk_identifier("SCEN"):
        if (scenery != nullptr) {
            return nullptr;
        }
        scenery = std::make_unique<NoLimits2SceneryChunk>();
        return scenery.get();
    case chunk_identifier("TERC"):
        if (terrain != nullptr) {
            return nullptr;
        }
        terrain = std::make_unique<NoLimits2NewNewTerrainChunk>();
        return terrain.get();
    case chunk_identifier("USPK"):
        if (used_packs != nullptr) {
            return nullptr;
        }
        used_packs = std::make_unique<NoLimits2UsedPacksChunk>();
        return used_packs.get();
    default:
        return nullptr;
    }
}
}
