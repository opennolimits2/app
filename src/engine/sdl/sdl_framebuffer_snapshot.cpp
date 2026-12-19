#include "engine/sdl/sdl_framebuffer_snapshot.hpp"

#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/sdl/present_hooks.hpp"
#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"
#include "engine/system.hpp"
#include "engine/utf8_path.hpp"
#include "engine/vulkan/vulkan_read_color_pixels_cache.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"

#include <cstddef>
#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace engine::sdl {

namespace {

using Clock = std::chrono::steady_clock;

struct SnapshotState {
    std::filesystem::path directory;
    std::vector<double> pending_seconds;
    std::optional<Clock::time_point> first_frame;
};

SnapshotState& snapshot_state() {
    static SnapshotState state;
    return state;
}

void append_big_endian(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (auto shift : {24, 16, 8, 0}) {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

void append_chunk(std::vector<std::uint8_t>& file, char const* type, std::vector<std::uint8_t> const& payload) {
    append_big_endian(file, static_cast<std::uint32_t>(payload.size()));
    std::vector<std::uint8_t> checked(type, type + 4);
    checked.insert(checked.end(), payload.begin(), payload.end());
    file.insert(file.end(), checked.begin(), checked.end());
    append_big_endian(file, static_cast<std::uint32_t>(crc32(0, checked.data(), static_cast<uInt>(checked.size()))));
}

bool write_png(std::filesystem::path const& path, std::int32_t width, std::int32_t height, std::vector<std::uint8_t> const& bottom_up) {
    auto const row_bytes = static_cast<std::size_t>(width) * 4;
    std::vector<std::uint8_t> filtered;
    filtered.reserve((row_bytes + 1) * static_cast<std::size_t>(height));
    for (auto row = height - 1; row >= 0; --row) {
        filtered.push_back(0);
        auto const* source = bottom_up.data() + static_cast<std::size_t>(row) * row_bytes;
        for (std::size_t column = 0; column < row_bytes; column += 4) {
            filtered.insert(filtered.end(), {source[column], source[column + 1], source[column + 2], 255});
        }
    }
    auto compressed_size = compressBound(static_cast<uLong>(filtered.size()));
    std::vector<std::uint8_t> compressed(compressed_size);
    if (compress2(compressed.data(), &compressed_size, filtered.data(), static_cast<uLong>(filtered.size()), 1) != Z_OK) {
        return false;
    }
    compressed.resize(compressed_size);
    std::vector<std::uint8_t> file = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    std::vector<std::uint8_t> header;
    append_big_endian(header, static_cast<std::uint32_t>(width));
    append_big_endian(header, static_cast<std::uint32_t>(height));
    header.insert(header.end(), {8, 6, 0, 0, 0});
    append_chunk(file, "IHDR", header);
    append_chunk(file, "IDAT", compressed);
    append_chunk(file, "IEND", {});
    std::ofstream stream(path, std::ios::binary);
    if (!stream) {
        return false;
    }
    stream.write(reinterpret_cast<char const*>(file.data()), static_cast<std::streamsize>(file.size()));
    return static_cast<bool>(stream);
}

void capture(double seconds) {
    auto const size = sdl::drawable_size(renderer_state().window);
    if (size.width <= 0 || size.height <= 0) {
        return;
    }
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height) * 4);
    if (auto* const vulkan_renderer = vulkan::VulkanRenderer::instance(); vulkan_renderer != nullptr) {
        vulkan::VulkanReadColorPixelsCache reader;
        ViewportRectangle const viewport = {.x = 0, .y = 0, .width = size.width, .height = size.height};
        auto const read = reader.start_read(&vulkan_renderer->context, nullptr, 0, &viewport, PixelFormat::rgba8, false) &&
                          reader.finish_read(nullptr, false, pixels.data());
        std::ostringstream vulkan_seconds_text;
        vulkan_seconds_text << seconds;
        auto const vulkan_path = snapshot_state().directory / ("frame_" + vulkan_seconds_text.str() + ".png");
        auto const vulkan_written = read && write_png(vulkan_path, size.width, size.height, pixels);
        std::fprintf(stderr, "snapshot: %s %dx%d %s\n", utf8_text(vulkan_path).c_str(), size.width, size.height, vulkan_written ? "written" : "failed");
        return;
    }
    GLint read_framebuffer = 0;
    GLint read_buffer = 0;
    GLint pack_alignment = 0;
    opengl::get_integerv(GL_READ_FRAMEBUFFER_BINDING, &read_framebuffer);
    opengl::get_integerv(GL_READ_BUFFER, &read_buffer);
    glGetIntegerv(GL_PACK_ALIGNMENT, &pack_alignment);
    opengl::bind_framebuffer(GL_READ_FRAMEBUFFER, 0);
    opengl::read_buffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    opengl::read_pixels(0, 0, size.width, size.height, 0x1908, GL_UNSIGNED_BYTE, pixels.data());
    glPixelStorei(GL_PACK_ALIGNMENT, pack_alignment);
    opengl::read_buffer(static_cast<GLenum>(read_buffer));
    opengl::bind_framebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read_framebuffer));
    std::ostringstream seconds_text;
    seconds_text << seconds;
    auto const path = snapshot_state().directory / ("frame_" + seconds_text.str() + ".png");
    auto const written = write_png(path, size.width, size.height, pixels);
    std::fprintf(stderr, "snapshot: %s %dx%d %s\n", utf8_text(path).c_str(), size.width, size.height, written ? "written" : "failed");
}

void capture_before_present() {
    auto& state = snapshot_state();
    auto const now = Clock::now();
    if (!state.first_frame) {
        state.first_frame = now;
    }
    auto const elapsed = std::chrono::duration<double>(now - *state.first_frame).count();
    while (!state.pending_seconds.empty() && elapsed >= state.pending_seconds.front()) {
        auto const seconds = state.pending_seconds.front();
        state.pending_seconds.erase(state.pending_seconds.begin());
        capture(seconds);
    }
}

}

void install_framebuffer_snapshot() {
    auto const directory = System::take_environment_variable("NL2_SNAPSHOT");
    auto const seconds = System::take_environment_variable("NL2_SNAPSHOT_SECONDS");
    if (directory.empty() || seconds.empty()) {
        return;
    }
    auto& state = snapshot_state();
    std::istringstream list(seconds);
    for (std::string item; std::getline(list, item, ',');) {
        char* end = nullptr;
        auto const value = std::strtod(item.c_str(), &end);
        if (end != item.c_str()) {
            state.pending_seconds.push_back(value);
        }
    }
    std::sort(state.pending_seconds.begin(), state.pending_seconds.end());
    if (state.pending_seconds.empty()) {
        return;
    }
    state.directory = directory;
    std::filesystem::create_directories(state.directory);
    sdl::PresentHooks::instance().add(&capture_before_present, nullptr);
}

}
