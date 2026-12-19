#include "engine/dds_file.hpp"

#include "engine/color.hpp"
#include "engine/log_function.hpp"
#include "engine/system.hpp"
#include "engine/texture_image.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {

namespace {

enum DDSLoadCode : std::int32_t {
    load_succeeded = 0,
    file_not_opened = -1,
    not_a_dds_file = -2,
    invalid_header_size = -4,
    missing_height_flag = -5,
    missing_width_flag = -6,
    missing_caps_flag = -7,
    missing_pixel_format_flag = -8,
    invalid_height = -9,
    invalid_width = -10,
    invalid_pixel_format_size = -11,
    unsupported_pixel_format = -12,
    invalid_mipmap_count = -13,
    mipmap_not_power_of_two = -14,
    not_a_texture = -20,
    invalid_cube_map_flags = -22,
    invalid_cube_map_depth = -23,
    invalid_depth_map_flags = -24,
    missing_complex_flag = -25,
    missing_cube_map_positive_x = -27,
    missing_cube_map_negative_x = -28,
    missing_cube_map_positive_y = -29,
    missing_cube_map_negative_y = -30,
    missing_cube_map_positive_z = -31,
    missing_cube_map_negative_z = -32,
    invalid_file_size = -35,
};

constexpr std::uint32_t DDS_HEADER_SIZE = 0x7c;
constexpr std::uint32_t DDS_PIXEL_FORMAT_SIZE = 0x20;
constexpr std::uint32_t RESERVED_HEADER_WORDS = 11;
constexpr std::uint32_t header_flag_caps = 0x1;
constexpr std::uint32_t header_flag_height = 0x2;
constexpr std::uint32_t header_flag_width = 0x4;
constexpr std::uint32_t header_flag_pixel_format = 0x1000;
constexpr std::uint32_t HEADER_FLAG_MIPMAP_COUNT = 0x20000;
constexpr std::uint32_t header_flag_depth = 0x800000;
constexpr std::uint32_t pixel_flag_alpha = 0x1;
constexpr std::uint32_t pixel_flag_rgb = 0x40;
constexpr std::uint32_t pixel_flag_yuv = 0x200;
constexpr std::uint32_t pixel_flag_luminance = 0x20000;
constexpr std::uint32_t caps_flag_complex = 0x8;
constexpr std::uint32_t caps_flag_texture = 0x1000;
constexpr std::uint32_t caps2_flag_cube_map = 0x200;
constexpr std::uint32_t CUBE_SIDE_FLAGS[] = {0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000};
constexpr DDSLoadCode CUBE_SIDE_CODES[] = {missing_cube_map_positive_x, missing_cube_map_negative_x, missing_cube_map_positive_y,
                                           missing_cube_map_negative_y, missing_cube_map_positive_z, missing_cube_map_negative_z};
constexpr std::int32_t BINARY_TEXT_DIGITS = 32;
constexpr std::uint32_t DXT1_FOUR_CHARACTER_CODE = 0x44585431;
constexpr std::uint32_t DXT3_FOUR_CHARACTER_CODE = 0x44585433;
constexpr std::uint32_t DXT5_FOUR_CHARACTER_CODE = 0x44585435;
constexpr std::uint32_t ATI2_FOUR_CHARACTER_CODE = 0x41544932;

struct PixelFormatDescription {
    std::uint32_t flags;
    std::uint32_t four_character_code;
    std::uint32_t bit_count;
    std::uint32_t red_mask;
    std::uint32_t green_mask;
    std::uint32_t blue_mask;
    std::uint32_t alpha_mask;
    std::uint32_t pitch;
    std::uint32_t width;
};

bool pitch_matches(PixelFormatDescription const& description, std::uint32_t bytes_per_pixel) {
    return description.pitch == 0 || description.pitch == description.width * bytes_per_pixel;
}

bool masks_match(PixelFormatDescription const& description, std::uint32_t red, std::uint32_t green, std::uint32_t blue, std::uint32_t alpha) {
    return description.red_mask == red && description.green_mask == green && description.blue_mask == blue && description.alpha_mask == alpha;
}

DDSFormat dds_format(PixelFormatDescription const& description) {
    auto const has_rgb = (description.flags & pixel_flag_rgb) != 0;
    auto const has_alpha = (description.flags & pixel_flag_alpha) != 0;
    auto const has_luminance = (description.flags & pixel_flag_luminance) != 0;
    auto const without_four_character_code = description.four_character_code == 0;
    if (description.bit_count == 32 && without_four_character_code && has_rgb && pitch_matches(description, 4)) {
        if (has_alpha && masks_match(description, 0xff0000, 0xff00, 0xff, 0xff000000)) {
            return DDSFormat::bgra8;
        }
        if (!has_alpha && masks_match(description, 0xff0000, 0xff00, 0xff, 0)) {
            return DDSFormat::bgrx8;
        }
    }
    if (description.bit_count == 24 && without_four_character_code && has_rgb && !has_alpha && pitch_matches(description, 3) &&
        masks_match(description, 0xff0000, 0xff00, 0xff, 0)) {
        return DDSFormat::bgr8;
    }
    if (description.bit_count == 16 && without_four_character_code && has_rgb && pitch_matches(description, 2)) {
        if (!has_alpha && masks_match(description, 0x7c00, 0x3e0, 0x1f, 0)) {
            return DDSFormat::bgr555;
        }
        if (!has_alpha && masks_match(description, 0xf800, 0x7e0, 0x1f, 0)) {
            return DDSFormat::bgr565;
        }
        if (has_alpha && masks_match(description, 0x7c00, 0x3e0, 0x1f, 0x8000)) {
            return DDSFormat::bgra5551;
        }
        if (has_alpha && masks_match(description, 0xf00, 0xf0, 0xf, 0xf000)) {
            return DDSFormat::bgra4444;
        }
    }
    if (description.bit_count == 16 && without_four_character_code && !has_rgb && has_luminance && has_alpha && pitch_matches(description, 2) &&
        masks_match(description, 0xff, 0, 0, 0xff00)) {
        return DDSFormat::luminance_alpha;
    }
    switch (description.four_character_code) {
    case DXT1_FOUR_CHARACTER_CODE:
        return DDSFormat::dxt1;
    case DXT3_FOUR_CHARACTER_CODE:
        return DDSFormat::dxt3;
    case DXT5_FOUR_CHARACTER_CODE:
        return DDSFormat::dxt5;
    case ATI2_FOUR_CHARACTER_CODE:
        return DDSFormat::red_green;
    default:
        return DDSFormat::none;
    }
}

std::int32_t load_images(DDSFile& dds, File* file, std::int32_t image_count) {
    do {
        auto image = std::make_unique<DDSImage>();
        if (!image->load(dds.format, dds.width, dds.height, dds.mipmap_count, file)) {
            System::set_last_error("DDSLoader: invalid file size");
            return invalid_file_size;
        }
        dds.images.push_back(std::move(image));
    } while (--image_count != 0);
    return load_succeeded;
}

}

bool DDSFile::has_complete_mipmaps() const {
    if (mipmap_count < 2 || !std::has_single_bit(static_cast<std::uint32_t>(width)) || !std::has_single_bit(static_cast<std::uint32_t>(height))) {
        return false;
    }
    auto const largest = width > height ? width : height;
    if (static_cast<std::uint32_t>(largest) < 2) {
        return true;
    }
    if (mipmap_count >= static_cast<std::int32_t>(std::bit_width(static_cast<std::uint32_t>(largest)))) {
        return true;
    }
    std::string text;
    path().get_text(text);
    log_at_level(LogLevel::warning)("%s: DDS file has incomplete set of mipmaps. Mipmaps will be disabled. (Dim=%dx%d, mipcount=%d)\n",
                                    text.c_str(), width, height, mipmap_count);
    return false;
}

std::int32_t DDSFile::fail(std::int32_t code, char const* message) {
    System::set_last_error(message);
    return code;
}

std::int32_t DDSFile::missing_cube_side(std::uint32_t capabilities) {
    for (std::size_t side = 0; side < std::size(CUBE_SIDE_FLAGS); ++side) {
        if ((capabilities & CUBE_SIDE_FLAGS[side]) == 0) {
            return fail(CUBE_SIDE_CODES[side], "DDSLoader: missing cubemap side");
        }
    }
    return load_succeeded;
}

std::int32_t DDSFile::unsupported_pixel_format_failure(std::uint32_t header_flags, std::uint32_t pixel_flags, std::uint32_t four_character_code,
                                                       std::uint32_t bit_count, std::uint32_t depth, std::uint32_t pitch, std::uint32_t red_mask,
                                                       std::uint32_t green_mask, std::uint32_t blue_mask, std::uint32_t alpha_mask) const {
    auto const binary_digits = [](std::uint32_t value) {
        auto digit_count = BINARY_TEXT_DIGITS;
        std::string text;
        text.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(digit_count)));
        while (digit_count > 0) {
            --digit_count;
            text.push_back(static_cast<char>('0' | ((value >> (digit_count & 31)) & 1)));
        }
        return text;
    };
    System::set_last_error("DDSLoader: unsupported pixelformat");
    log_detail("DDSLoader: unsupported pixelformat\n");
    {
        auto const text = binary_digits(header_flags);
        log_detail("Flags: %d (0b%s)\n", header_flags, text.c_str());
    }
    {
        auto const text = binary_digits(pixel_flags);
        log_detail("PFFlags: %d (0b%s)\n", pixel_flags, text.c_str());
    }
    log_detail("MipmapCount: %d\n", mipmap_count);
    log_detail("RGB: %s\n", (pixel_flags & pixel_flag_rgb) != 0 ? "true" : "false");
    log_detail("Alpha: %s\n", (pixel_flags & pixel_flag_alpha) != 0 ? " true" : "false");
    log_detail("Luminance: %s\n", (pixel_flags & pixel_flag_luminance) != 0 ? " true" : "false");
    log_detail("YUV: %s\n", (pixel_flags & pixel_flag_yuv) != 0 ? " true" : "false");
    log_detail("FourCC: 0x%x\n", four_character_code);
    log_detail("BitCount: %d\n", bit_count);
    log_detail("Depth: %d\n", depth);
    log_detail("Pitch: %d\n", pitch);
    log_detail("Width: %d\n", width);
    log_detail("Height: %d\n", height);
    log_detail("RBitMask: 0x%x\n", red_mask);
    log_detail("GBitMask: 0x%x\n", green_mask);
    log_detail("BBitMask: 0x%x\n", blue_mask);
    log_detail("ABitMask: 0x%x\n", alpha_mask);
    return unsupported_pixel_format;
}

std::int32_t DDSFile::load_contents(File* file) {
    std::uint32_t header_flags = 0;
    std::uint32_t scratch = 0;
    width = 0;
    height = 0;
    mipmap_count = 0;
    type = DDSTextureType::none;
    format = DDSFormat::none;
    images.clear();
    path().clear();
    path().assign(file->path());
    if (!file->open_for_reading()) {
        return file_not_opened;
    }
    type = DDSTextureType::two_dimensional;
    if (static_cast<std::uint64_t>(file->size()) <= 0x7f) {
        return fail(not_a_dds_file, "DDSLoader: not a DDS file");
    }
    file->read_uint32_big_endian(scratch);
    if (scratch != DDS_MAGIC) {
        return fail(not_a_dds_file, "DDSLoader: not a DDS file");
    }
    file->read_uint32(scratch);
    if (scratch != DDS_HEADER_SIZE) {
        return fail(invalid_header_size, "DDSLoader: invalid size");
    }
    file->read_uint32(header_flags);
    if ((header_flags & header_flag_height) == 0) {
        return fail(missing_height_flag, "DDSLoader: no height");
    }
    if ((header_flags & header_flag_width) == 0) {
        return fail(missing_width_flag, "DDSLoader: no width");
    }
    if ((header_flags & header_flag_caps) == 0) {
        return fail(missing_caps_flag, "DDSLoader: no caps");
    }
    if ((header_flags & header_flag_pixel_format) == 0) {
        return fail(missing_pixel_format_flag, "DDSLoader: no pixelformat");
    }
    std::uint32_t read_height = 0;
    file->read_uint32(read_height);
    height = static_cast<std::int32_t>(read_height);
    if (height == 0) {
        return fail(invalid_height, "DDSLoader: invalid height");
    }
    std::uint32_t read_width = 0;
    file->read_uint32(read_width);
    width = static_cast<std::int32_t>(read_width);
    if (width == 0) {
        return fail(invalid_width, "DDSLoader: invalid width");
    }
    file->read_uint32(scratch);
    auto const pitch = scratch;
    file->read_uint32(scratch);
    std::uint32_t depth = 0;
    if ((header_flags & header_flag_depth) != 0) {
        depth = scratch;
        type = DDSTextureType::volume;
    }
    file->read_uint32(scratch);
    mipmap_count = static_cast<std::int32_t>((header_flags & HEADER_FLAG_MIPMAP_COUNT) != 0 ? scratch : 1);
    for (std::uint32_t reserved = 0; reserved < RESERVED_HEADER_WORDS; ++reserved) {
        file->read_uint32(scratch);
    }
    file->read_uint32(scratch);
    if (scratch != DDS_PIXEL_FORMAT_SIZE) {
        return fail(invalid_pixel_format_size, "DDSLoader: invalid pixelformat size");
    }
    std::uint32_t pixel_flags = 0;
    std::uint32_t four_character_code = 0;
    std::uint32_t bit_count = 0;
    std::uint32_t red_mask = 0;
    std::uint32_t green_mask = 0;
    std::uint32_t blue_mask = 0;
    std::uint32_t alpha_mask = 0;
    file->read_uint32(pixel_flags);
    file->read_uint32_big_endian(four_character_code);
    file->read_uint32(bit_count);
    file->read_uint32(red_mask);
    file->read_uint32(green_mask);
    file->read_uint32(blue_mask);
    file->read_uint32(alpha_mask);
    std::uint32_t capabilities = 0;
    std::uint32_t capabilities2 = 0;
    file->read_uint32(capabilities);
    file->read_uint32(capabilities2);
    file->read_uint32(scratch);
    file->read_uint32(scratch);
    file->read_uint32(scratch);
    auto const format = dds_format({
        .flags = pixel_flags,
        .four_character_code = four_character_code,
        .bit_count = bit_count,
        .red_mask = red_mask,
        .green_mask = green_mask,
        .blue_mask = blue_mask,
        .alpha_mask = alpha_mask,
        .pitch = pitch,
        .width = static_cast<std::uint32_t>(width),
    });
    if (format == DDSFormat::none) {
        return unsupported_pixel_format_failure(header_flags, pixel_flags, four_character_code, bit_count, depth, pitch, red_mask, green_mask, blue_mask,
                                                alpha_mask);
    }
    this->format = format;
    auto mipmapped = false;
    if (mipmap_count == 0) {
        mipmap_count = 1;
    } else {
        auto const mipmap_count = static_cast<std::uint32_t>(this->mipmap_count);
        if (mipmap_count > DDS_MAXIMUM_MIPMAP_COUNT) {
            return fail(invalid_mipmap_count, "DDSLoader: invalid mipmap count");
        }
        if (mipmap_count >= 2) {
            if (!std::has_single_bit(static_cast<std::uint32_t>(width)) || !std::has_single_bit(static_cast<std::uint32_t>(height))) {
                return fail(mipmap_not_power_of_two, "DDSLoader: mipmapped texture not power of 2");
            }
            mipmapped = true;
        }
    }
    if ((capabilities & caps_flag_texture) == 0) {
        return fail(not_a_texture, "DDSLoader: Error, not a texture");
    }
    auto image_count = std::int32_t{1};
    if ((capabilities2 & caps2_flag_cube_map) != 0) {
        type = DDSTextureType::cube_map;
        if ((capabilities & caps_flag_complex) == 0) {
            return fail(invalid_cube_map_flags, "DDSLoader: invalid cubemap flags");
        }
        if (depth != 0) {
            return fail(invalid_cube_map_depth, "DDSLoader: invalid cubemap depth");
        }
        if (auto const code = missing_cube_side(capabilities2); code != load_succeeded) {
            return code;
        }
        image_count = CUBE_SIDE_COUNT;
    } else if (depth == 0) {
        auto const missing_complex = mipmapped && (capabilities & caps_flag_complex) == 0;
        if (missing_complex) {
            System::set_last_error("DDSLoader: missing FLAG_DDSCAPS_COMPLEX flag");
            log_detail("DDSLoader: missing FLAG_DDSCAPS_COMPLEX flag\n");
            log_detail("DDSCAPS_COMPLEX: %d\n", (capabilities >> 3) & 1);
            log_detail("Mipmapcount: %d\n", mipmap_count);
            return missing_complex_flag;
        }
        if (type == DDSTextureType::cube_map) {
            if (auto const code = missing_cube_side(capabilities2); code != load_succeeded) {
                return code;
            }
            image_count = CUBE_SIDE_COUNT;
        }
    } else {
        type = DDSTextureType::volume;
        if ((capabilities & caps_flag_complex) == 0) {
            return fail(invalid_depth_map_flags, "DDSLoader: invalid depthmap flags");
        }
        if (static_cast<std::int32_t>(depth) < 1) {
            return load_succeeded;
        }
        image_count = static_cast<std::int32_t>(depth);
    }
    return load_images(*this, file, image_count);
}

std::int32_t DDSFile::load(File* file) {
    auto const code = load_contents(file);
    if (file->is_opened_for_reading()) {
        file->close();
    }
    return code;
}

namespace {
constexpr std::uint32_t SAVABLE_FORMAT_COUNT = 3;

constexpr std::uint32_t HEADER_SIZE = 0x7c;

constexpr std::uint32_t base_header_flags = 0x1007;

constexpr std::uint32_t mipmap_header_flag = 0x20000;

constexpr std::uint32_t depth_header_flag = 0x800000;

constexpr std::uint32_t PIXEL_FORMAT_SIZE = 0x20;

constexpr std::uint32_t red_mask = 0xff0000;

constexpr std::uint32_t green_mask = 0xff00;

constexpr std::uint32_t blue_mask = 0xff;

constexpr std::uint32_t TEXTURE_CAPABILITIES = 0x1000;

constexpr std::uint32_t COMPLEX_CAPABILITIES = 0x1008;

constexpr std::uint32_t CUBE_MAP_ALL_FACES_CAPABILITIES = 0xfe00;

constexpr std::array<std::uint32_t, SAVABLE_FORMAT_COUNT> ALPHA_MASKS = {0, 0xff000000, 0};

constexpr std::array<std::uint32_t, SAVABLE_FORMAT_COUNT> BIT_COUNTS = {0x20, 0x20, 0x18};

constexpr std::array<std::uint32_t, SAVABLE_FORMAT_COUNT> PIXEL_FORMAT_FLAGS = {0x40, 0x41, 0x40};
}

bool DDSFile::save(File* file) {
    if (format < DDSFormat::bgrx8 || format > DDSFormat::bgr8) {
        log_error("DDSPixelFormat not supported\n");
        return false;
    }
    auto const table_index = static_cast<std::uint32_t>(format) - static_cast<std::uint32_t>(DDSFormat::bgrx8);
    auto const alpha_mask = ALPHA_MASKS[table_index];
    auto const bit_count = BIT_COUNTS[table_index];
    auto const format_flags = PIXEL_FORMAT_FLAGS[table_index];
    std::uint32_t capabilities = TEXTURE_CAPABILITIES;
    std::uint32_t header_flags = base_header_flags;
    std::uint64_t depth = 0;
    std::uint32_t cube_flags = 0;
    switch (type) {
    case DDSTextureType::two_dimensional:
        capabilities = mipmap_count > 1 ? COMPLEX_CAPABILITIES : TEXTURE_CAPABILITIES;
        if (images.size() != 1) {
            log_error("DDS_2D: must contain 1 image\n");
            return false;
        }
        break;
    case DDSTextureType::volume: {
        if (images.empty()) {
            log_error("DDS_3D: must contain at least 1 image\n");
            return false;
        }
        depth = images.size();
        header_flags = base_header_flags | depth_header_flag;
        capabilities = COMPLEX_CAPABILITIES;
        break;
    }
    case DDSTextureType::cube_map:
        if (images.size() != 6) {
            log_error("DDS_Cube: must contain 6 images\n");
            return false;
        }
        cube_flags = CUBE_MAP_ALL_FACES_CAPABILITIES;
        capabilities = COMPLEX_CAPABILITIES;
        break;
    default:
        log_error("DDSTextureType not supported\n");
        return false;
    }
    auto const was_open = file->is_opened_for_writing();
    if (!was_open) {
        file->open_for_writing();
    }
    file->write_uint32_big_endian(DDS_MAGIC);
    file->write_uint32(HEADER_SIZE);
    file->write_uint32(mipmap_count > 1 ? (header_flags | mipmap_header_flag) : header_flags);
    file->write_uint32(static_cast<std::uint32_t>(height));
    file->write_uint32(static_cast<std::uint32_t>(width));
    file->write_uint32(0);
    file->write_uint32(static_cast<std::uint32_t>(depth));
    file->write_uint32(static_cast<std::uint32_t>(mipmap_count));
    for (std::int32_t reserved = 0; reserved < 11; ++reserved) {
        file->write_uint32(0);
    }
    file->write_uint32(PIXEL_FORMAT_SIZE);
    file->write_uint32(format_flags);
    file->write_uint32_big_endian(0);
    file->write_uint32(bit_count);
    file->write_uint32(red_mask);
    file->write_uint32(green_mask);
    file->write_uint32(blue_mask);
    file->write_uint32(alpha_mask);
    file->write_uint32(capabilities);
    file->write_uint32(cube_flags);
    file->write_uint32(0);
    file->write_uint32(0);
    file->write_uint32(0);
    for (auto const& image : images) {
        file->write(image->owned_data.data(), image->owned_data.size(), 1);
    }
    if (!was_open) {
        file->close();
    }
    return true;
}

void DDSFile::swap_bytes(std::uint8_t* block, std::size_t first, std::size_t second) {
    std::swap(block[first], block[second]);
}

void DDSFile::flip_color_indices(std::uint8_t* indices, std::int32_t last_row_height) {
    if (last_row_height == 4) {
        swap_bytes(indices, 0, 3);
        swap_bytes(indices, 1, 2);
    } else if (last_row_height == 3) {
        swap_bytes(indices, 0, 2);
    } else if (last_row_height == 2) {
        swap_bytes(indices, 0, 1);
    }
}

void DDSFile::swap_halfwords(std::uint8_t* block, std::size_t first, std::size_t second) {
    std::uint16_t first_value;
    std::uint16_t second_value;
    std::memcpy(&first_value, block + first, sizeof(first_value));
    std::memcpy(&second_value, block + second, sizeof(second_value));
    std::memcpy(block + first, &second_value, sizeof(second_value));
    std::memcpy(block + second, &first_value, sizeof(first_value));
}

void DDSFile::flip_alpha_indices(std::uint8_t* indices, std::int32_t last_row_height) {
    if (last_row_height == 4) {
        std::uint32_t const second_half = indices[3] | static_cast<std::uint32_t>(indices[4]) << 8;
        std::uint32_t const second_wide = second_half | static_cast<std::uint32_t>(indices[5]) << 16;
        std::uint32_t const first_half = indices[0] | static_cast<std::uint32_t>(indices[1]) << 8;
        std::uint32_t const first_wide = first_half | static_cast<std::uint32_t>(indices[2]) << 16;
        auto const fourth_row = second_wide >> 12;
        indices[0] = static_cast<std::uint8_t>(fourth_row);
        std::uint32_t const combined_second = (fourth_row & 0xfff) | second_half << 12;
        indices[1] = static_cast<std::uint8_t>(combined_second >> 8);
        indices[2] = static_cast<std::uint8_t>(second_half >> 4);
        auto const second_row = first_wide >> 12;
        indices[3] = static_cast<std::uint8_t>(second_row);
        std::uint32_t const combined_first = (second_row & 0xfff) | first_half << 12;
        indices[4] = static_cast<std::uint8_t>(combined_first >> 8);
        indices[5] = static_cast<std::uint8_t>(first_half >> 4);
    } else if (last_row_height == 3) {
        std::uint32_t const fifth = indices[3];
        std::uint32_t const sixth_shifted = static_cast<std::uint32_t>(indices[4]) << 8;
        std::uint32_t const third = indices[0];
        std::uint32_t const fourth = indices[1];
        std::uint32_t const fourth_shifted = fourth << 8;
        std::uint32_t const carried = (sixth_shifted & 0xf00) | third << 12;
        std::uint32_t const joined = third | fourth << 8;
        std::uint32_t const merged = (sixth_shifted & ~0xfffu) | (fourth_shifted & 0xfff);
        indices[3] = static_cast<std::uint8_t>(third);
        indices[0] = static_cast<std::uint8_t>(fifth);
        indices[1] = static_cast<std::uint8_t>(carried >> 8);
        indices[2] = static_cast<std::uint8_t>(joined >> 4);
        indices[4] = static_cast<std::uint8_t>(merged >> 8);
    } else if (last_row_height == 2) {
        std::uint32_t const third = indices[0];
        std::uint32_t const fourth = indices[1];
        std::uint32_t const fifth = indices[2];
        std::uint32_t const spread = fourth << 8 | fifth << 16;
        auto const shifted = spread >> 12;
        indices[0] = static_cast<std::uint8_t>(shifted);
        std::uint32_t const merged_high = (shifted & ~(0xffu << 12)) | third << 12;
        std::uint32_t const merged_low = third | fourth << 8;
        indices[1] = static_cast<std::uint8_t>(merged_high >> 8);
        indices[2] = static_cast<std::uint8_t>(merged_low >> 4);
    }
}
}
