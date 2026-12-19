#include "engine/bitmap_loader_and_saver.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/bmp_bitmap_loader_and_saver.hpp"
#include "engine/dds_bitmap_loader_and_saver.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gif_bitmap_loader_and_saver.hpp"
#include "engine/job_state.hpp"
#include "engine/jpeg_bitmap_loader_and_saver.hpp"
#include "engine/png_bitmap_loader_and_saver.hpp"
#include "engine/string_tools.hpp"
#include "engine/targa_bitmap_loader_and_saver.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <utility>

namespace engine {
namespace {
constexpr std::int32_t status_missing_file = 1;
constexpr std::int32_t status_unopened_file = 2;
constexpr std::int32_t status_empty_file = 3;
constexpr std::int32_t status_incomplete_read = 4;
constexpr std::int32_t status_failed_open = 1;

void decode_with(IntrusivePointer<Bitmap>& bitmap, JobState& job, File* file, BitmapLoaderAndSaver const& loader_and_saver, char const* failure) {
    bitmap = create_bitmap();
    auto const status = loader_and_saver.load_file(bitmap.get(), file);
    if (status == 0) {
        return;
    }
    job.add_load_error(create_invalid_format_error(file->path(), failure, status));
    bitmap.reset();
}
}

std::int32_t BitmapLoaderAndSaver::load_file(Bitmap* bitmap, File* file) const {
    if (file == nullptr) {
        return status_missing_file;
    }
    if (!file->open_for_reading()) {
        return status_unopened_file;
    }
    auto const size = file->size();
    if (size == 0) {
        file->close();
        return status_empty_file;
    }
    AlignedBuffer buffer;
    buffer.data = static_cast<std::uint8_t*>(allocate_aligned_memory(static_cast<std::size_t>(size)));
    auto const read = file->read(buffer.data, 1, static_cast<std::size_t>(size));
    file->close();
    if (read != static_cast<std::size_t>(size)) {
        return status_incomplete_read;
    }
    return load(buffer.data, static_cast<std::size_t>(size), bitmap);
}

std::int32_t BitmapLoaderAndSaver::load_memory(Bitmap* bitmap, std::uint8_t const* data, std::size_t size) const {
    return load(data, size, bitmap);
}

std::int32_t BitmapLoaderAndSaver::save_to_file(Bitmap* bitmap, FilePath const& path, bool append_extension, bool with_alpha,
                                                std::uint8_t quality) {
    FilePath file_path = path;
    if (append_extension) {
        file_path.append(extension());
    }
    auto const file = open_normal_file(file_path);
    if (file == nullptr) {
        return status_failed_open;
    }
    if (!file->open_for_writing()) {
        return status_failed_open;
    }
    auto const status = save(file.get(), bitmap, with_alpha ? BitmapSaveLayout::rgba : BitmapSaveLayout::rgb, quality);
    file->close();
    return status;
}

BitmapLoaderAndSaverReference create_png_bitmap_loader_and_saver(bool minimum_sum_heuristic) {
    return std::make_unique<PNG::PNGBitmapLoaderAndSaver>(minimum_sum_heuristic);
}

BitmapLoaderAndSaverReference create_jpeg_bitmap_loader_and_saver() {
    return std::make_unique<JPEGBitmapLoaderAndSaver>();
}

BitmapLoaderAndSaverReference create_dds_bitmap_loader_and_saver() {
    return std::make_unique<DDSBitmapLoaderAndSaver>();
}

IntrusivePointer<Bitmap> decode_bitmap(JobState& job, File* file) {
    IntrusivePointer<Bitmap> bitmap;
    std::string extension;
    file->path().get_extension(extension);
    to_lower(extension);
    BitmapLoaderAndSaverReference loader_and_saver;
    if (extension == ".tga") {
        loader_and_saver = std::make_unique<TargaBitmapLoaderAndSaver>();
        decode_with(bitmap, job, file, *loader_and_saver, "Cannot read TGA-File");
    } else if (extension == ".jpg") {
        loader_and_saver = create_jpeg_bitmap_loader_and_saver();
        decode_with(bitmap, job, file, *loader_and_saver, "Cannot read JPG-File");
    } else if (extension == ".bmp") {
        loader_and_saver = std::make_unique<BMPBitmapLoaderAndSaver>();
        decode_with(bitmap, job, file, *loader_and_saver, "Cannot read BMP-File");
    } else if (extension == ".png") {
        loader_and_saver = create_png_bitmap_loader_and_saver(false);
        decode_with(bitmap, job, file, *loader_and_saver, "Cannot read PNG-File");
    } else if (string_equals(extension, ".dds")) {
        loader_and_saver = create_dds_bitmap_loader_and_saver();
        decode_with(bitmap, job, file, *loader_and_saver, "Cannot read DDS-File");
    } else if (string_equals(extension, ".gif")) {
        loader_and_saver = std::make_unique<GIFBitmapLoaderAndSaver>();
        decode_with(bitmap, job, file, *loader_and_saver, "Cannot read GIF-File");
    } else {
        job.add_load_error(create_unsupported_file_format_error(file->path(), "Unsupported picture file format"));
    }
    return bitmap;
}

IntrusivePointer<Bitmap> load_bitmap(JobState& job, FilePath const& path) {
    IntrusivePointer<Bitmap> bitmap;
    auto const file = job.open_file(path, false);
    if (file != nullptr) {
        bitmap = decode_bitmap(job, file.get());
    }
    return bitmap;
}
}
