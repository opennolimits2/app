#include "engine/gltf_loader.hpp"

#include "engine/binary_file.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file.hpp"
#include "engine/gltf_asset.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace engine {

namespace {

constexpr std::array<unsigned char, 4> JPEG_SIGNATURE = {0xff, 0xd8, 0xff, 0xe0};
constexpr std::array<unsigned char, 4> PNG_SIGNATURE = {0x89, 0x50, 0x4e, 0x47};

}

bool GltfLoadContext::store_decoded_image(BitmapLoaderAndSaverReference const& loader, int image_index, std::string* error, char const* error_format,
                                          char const* loaded_format, tinygltf::Image* image, unsigned char const* bytes, int size) const {
    auto bitmap = create_bitmap();
    auto const code = loader->load_memory(bitmap.get(), bytes, static_cast<std::size_t>(size));
    if (code != 0) {
        if (error != nullptr) {
            format_text(*error, error_format, code);
        }
        return false;
    }
    log_verbose(loaded_format, bitmap->size.width, bitmap->size.height);
    auto& loaded_objects = asset->loaded_objects;
    auto const index = static_cast<std::size_t>(image_index);
    if (index >= loaded_objects.size()) {
        loaded_objects.resize(static_cast<std::size_t>(image_index + 1));
    }
    auto* const incoming = bitmap.get() == nullptr ? nullptr : &reference_counted_part(*bitmap.get());
    if (incoming != loaded_objects[index].get()) {
        loaded_objects[index] = IntrusivePointer<RefObject>::retained(incoming);
    }
    image->width = 0;
    image->height = 0;
    return true;
}

bool gltf_file_exists(std::string const& path, void* user_data) {
    FilePath file_path;
    file_path.set_text(path.c_str());
    auto const exists = File::path_exists(file_path);
    if (!exists) {
        static_cast<GltfLoadContext*>(user_data)->job->add_file_failure(file_path, false);
    }
    return exists;
}

std::string gltf_expand_file_path(std::string const& path, void* user_data) {
    FilePath expanded;
    {
        FilePath const relative{path};
        static_cast<GltfLoadContext*>(user_data)->directory.resolve_relative(relative, expanded);
    }
    return expanded.text;
}

bool gltf_read_whole_file(std::vector<unsigned char>* bytes, std::string* error, std::string const& path, void* user_data) {
    FilePath const file_path{path};
    if (bytes == nullptr) {
        if (error != nullptr) {
            error->assign("buf is null");
        }
        return false;
    }
    bytes->clear();
    auto* const context = static_cast<GltfLoadContext*>(user_data);
    if (!context->reads_image_contents) {
        std::string extension;
        file_path.get_extension(extension);
        to_lower(extension);
        if (extension == ".png" || extension == ".jpg" || extension == ".jpeg") {
            context->asset->paths.push_back(file_path);
            bytes->resize(1);
            (*bytes)[0] = '0';
            return true;
        }
    }
    if (!load_binary_file(*context->job, file_path, *bytes)) {
        context->job->add_file_failure(file_path, false);
        if (error != nullptr) {
            error->assign("cannot read file");
        }
        return false;
    }
    context->asset->paths.push_back(file_path);
    return true;
}

bool gltf_write_whole_file(std::string*, std::string const& path, std::vector<unsigned char> const&, void*) {
    log_verbose("writeWholeFileCallback: %s\n", path.c_str());
    return false;
}

bool gltf_load_image_data(tinygltf::Image* image, int image_index, std::string* error, std::string*, int, int, unsigned char const* bytes,
                          int size, void* user_data) {
    if (image_index < 0) {
        if (error != nullptr) {
            error->assign("image index is < 0");
        }
        return false;
    }
    if (size <= 3) {
        image->width = 0;
        image->height = 0;
        return true;
    }
    auto const& context = *static_cast<GltfLoadContext const*>(user_data);
    if (bytes[0] == JPEG_SIGNATURE[0]) {
        if (bytes[1] != JPEG_SIGNATURE[1] || bytes[2] != JPEG_SIGNATURE[2] || bytes[3] != JPEG_SIGNATURE[3]) {
            return false;
        }
        auto const loader = create_jpeg_bitmap_loader_and_saver();
        return context.store_decoded_image(loader, image_index, error, "JPG Error code %d", "Loaded JPG: %d x %d\n", image, bytes, size);
    }
    if (bytes[0] != PNG_SIGNATURE[0] || bytes[1] != PNG_SIGNATURE[1] || bytes[2] != PNG_SIGNATURE[2] || bytes[3] != PNG_SIGNATURE[3]) {
        return false;
    }
    auto const loader = create_png_bitmap_loader_and_saver(false);
    return context.store_decoded_image(loader, image_index, error, "PNG Error code %d", "Loaded PNG: %d x %d\n", image, bytes, size);
}

}
