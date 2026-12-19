#include "nolimits/beam_node.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

BeamNode BeamNode::read(File* file) {
    auto const type = static_cast<SupportHandleType>(ChunkedFile::read_uint32(file));
    auto const first = ChunkedFile::read_uint32(file);
    auto const second = ChunkedFile::read_uint32(file);
    auto const third = ChunkedFile::read_uint32(file);
    switch (type) {
    case SupportHandleType::free_node:
    case SupportHandleType::footer_node:
        return {.type = type, .parameters = {first, 0, 0}};
    case SupportHandleType::rail_node:
        return {.type = type, .parameters = {first, second, third}};
    case SupportHandleType::beam_node:
        return {.type = type, .parameters = {first, second, 0}};
    default:
        return {.type = SupportHandleType::none, .parameters = {0, 0, 0}};
    }
}

void BeamNode::write(File* file) const {
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(type));
    for (auto const parameter : parameters) {
        ChunkedFile::write_uint32(file, parameter);
    }
}

BeamNode BeamNode::from_handle(SupportHandle const& handle) {
    return {.type = handle.type,
            .parameters = {static_cast<std::uint32_t>(handle.index), static_cast<std::uint32_t>(handle.sub_index),
                           static_cast<std::uint32_t>(handle.rail_index)}};
}
}
