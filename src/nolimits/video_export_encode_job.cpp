#include "nolimits/video_export_encoder.hpp"

#include "engine/allege.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/jpeg_bitmap_loader_and_saver.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {

namespace {

constexpr std::uint8_t JPEG_MARKER_PREFIX = 0xff;
constexpr std::uint8_t JPEG_START_OF_IMAGE = 0xd8;
constexpr std::uint8_t JPEG_APPLICATION_SEGMENT = 0xe0;
constexpr std::uint8_t JPEG_SEGMENT_LENGTH_HIGH = 0x00;
constexpr std::uint8_t JPEG_SEGMENT_LENGTH_LOW = 0x3e;
constexpr std::array<std::uint8_t, 4> AVI_JPEG_SIGNATURE = {0x41, 0x56, 0x49, 0x31};
constexpr std::int32_t JPEG_PADDING_COUNT = 0x37;

}

void write_jpeg_frame(std::vector<std::uint8_t>& output, engine::Bitmap* bitmap, std::uint8_t quality, std::int32_t field) {
    engine::IntrusivePointer<engine::File> file;
    {
        engine::FilePath path;
        file = engine::intern::create_memory_file(path, 0, nullptr, false);
    }
    file->open_for_writing();
    auto const saver = std::make_unique<engine::JPEGBitmapLoaderAndSaver>();
    saver->motion_jpeg_frame = true;
    saver->save(file.get(), bitmap, engine::BitmapSaveLayout::rgb, quality);
    file->close();
    auto* const data = engine::intern::memory_file_data(file.get());
    ASSERT(data != nullptr);
    output.push_back(JPEG_MARKER_PREFIX);
    output.push_back(JPEG_START_OF_IMAGE);
    output.push_back(JPEG_MARKER_PREFIX);
    output.push_back(JPEG_APPLICATION_SEGMENT);
    output.push_back(JPEG_SEGMENT_LENGTH_HIGH);
    output.push_back(JPEG_SEGMENT_LENGTH_LOW);
    for (auto const signature_byte : AVI_JPEG_SIGNATURE) {
        output.push_back(signature_byte);
    }
    output.push_back(static_cast<std::uint8_t>(field));
    for (std::int32_t index = 0; index != JPEG_PADDING_COUNT; ++index) {
        output.push_back(0x20);
    }
    std::ptrdiff_t skip = 0;
    if (data->size() > 1 && (*data)[0] == JPEG_MARKER_PREFIX) {
        skip = (*data)[1] == JPEG_START_OF_IMAGE ? 2 : 0;
    }
    output.insert(output.end(), data->data() + skip, data->data() + data->size());
}

}
