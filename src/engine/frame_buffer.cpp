#include "engine/frame_buffer.hpp"

#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"

#include <cstdint>

namespace engine {
namespace {
constexpr std::int32_t UNKNOWN_SIZE = -1;

constexpr std::int32_t INCONSISTENT_SIZE = -2;
}

FrameBuffer::FrameBuffer(FrameBufferUsage usage) : attachment_bits(static_cast<std::uint32_t>(usage)) {
    register_renderer_object();
}

FrameBuffer::~FrameBuffer() {
    unregister_renderer_object();
}

void FrameBuffer::begin_modify() {
    reset_attachment_sizes();
}

void FrameBuffer::reset_attachment_sizes() {
    sample_count = UINT8_MAX;
    sample_count_mismatch = false;
    width = UNKNOWN_SIZE;
    height = UNKNOWN_SIZE;
}

void FrameBuffer::add_attachment_size(std::int32_t attachment_width, std::int32_t attachment_height, std::uint8_t attachment_sample_count) {
    if (width != UNKNOWN_SIZE && width != attachment_width) {
        attachment_width = INCONSISTENT_SIZE;
    }
    width = attachment_width;
    if (height != UNKNOWN_SIZE && height != attachment_height) {
        attachment_height = INCONSISTENT_SIZE;
    }
    height = attachment_height;
    if (sample_count == UINT8_MAX) {
        sample_count = attachment_sample_count;
        return;
    }
    if (sample_count != attachment_sample_count) {
        sample_count_mismatch = true;
    }
}

FrameBufferStatus FrameBuffer::check_attachment_sizes(bool report) {
    if (sample_count == UINT8_MAX || height == UNKNOWN_SIZE || width == UNKNOWN_SIZE) {
        if (report) {
            log_leveled(LogLevel::warning, "%s\n", "Framebuffer is incomplete");
        }
        return FrameBufferStatus::incomplete;
    }
    if (height == INCONSISTENT_SIZE || width == INCONSISTENT_SIZE) {
        if (report) {
            log_leveled(LogLevel::warning, "%s\n", "Framebuffer sizes do not match");
        }
        return FrameBufferStatus::incompatible;
    }
    if (!sample_count_mismatch) {
        return FrameBufferStatus::complete;
    }
    if (report) {
        log_leveled(LogLevel::warning, "%s\n", "Framebuffer MSAA modes do not match");
    }
    return FrameBufferStatus::incompatible;
}
}
