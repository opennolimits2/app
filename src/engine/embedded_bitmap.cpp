#include "engine/embedded_bitmap.hpp"

#include "engine/base64_decoding.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {

IntrusivePointer<Bitmap> load_embedded_bitmap(JobState& job, XMLTagElement const* parent, char const* name) {
    IntrusivePointer<Bitmap> bitmap;
    if (name == nullptr || name[0] == 0) {
        return bitmap;
    }
    auto iterator = parent->tag_elements(name);
    auto const* const tag = iterator.next();
    if (tag == nullptr) {
        return bitmap;
    }
    auto const* const text = tag->cdata();
    if (text == nullptr) {
        return bitmap;
    }
    std::vector<std::uint8_t> bytes;
    if (!decode_base64(text, bytes)) {
        add_job_warning_formatted(job, "%s", "Cannot decode bitmap image");
        return bitmap;
    }
    auto const memory_file = intern::create_memory_file(FilePath{}, 0, nullptr, false);
    memory_file->open_for_writing();
    memory_file->write(bytes.data(), bytes.size(), 1);
    memory_file->close();
    auto const loader_and_saver = create_png_bitmap_loader_and_saver(false);
    bitmap = create_bitmap();
    auto const status = loader_and_saver->load_file(bitmap.get(), memory_file.get());
    if (status != 0) {
        add_job_warning_formatted(job, "Cannot load bitmap image (Code: %d)", status);
        bitmap.reset();
    }
    return bitmap;
}

bool save_embedded_bitmap(JobState& job, Bitmap* bitmap, char const* name, XMLTagElement* parent) {
    if (bitmap == nullptr) {
        return false;
    }
    if (name == nullptr) {
        return false;
    }
    if (name[0] == 0) {
        return false;
    }
    IntrusivePointer<File> memory_file;
    {
        FilePath const path;
        memory_file = intern::create_memory_file(path, 0, nullptr, false);
    }
    memory_file->open_for_writing();
    auto const loader_and_saver = create_png_bitmap_loader_and_saver(false);
    auto const status = loader_and_saver->save(memory_file.get(), bitmap, BitmapSaveLayout::rgba, 0xff);
    if (status != 0) {
        job.add_error_formatted("Cannot save bitmap image (Code: %d)", status);
        return false;
    }
    std::vector<std::uint8_t> data;
    memory_file->close();
    memory_file->open_for_reading();
    auto const size = memory_file->size();
    if (size != 0) {
        data = std::vector<std::uint8_t>(static_cast<std::size_t>(size));
    }
    memory_file->read(data.data(), static_cast<std::size_t>(size), 1);
    std::string text;
    encode_base64(data.data(), static_cast<std::size_t>(size), text);
    parent->add_tag_element(name)->add_cdata(text);
    memory_file->close();
    return true;
}

}
