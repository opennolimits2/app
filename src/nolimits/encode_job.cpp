#include "nolimits/encode_job.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/color.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/jpeg_bitmap_loader_and_saver.hpp"
#include "nolimits/video_export_encoder.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
namespace {
constexpr std::int32_t JPEG_QUALITY_MAXIMUM = 0xff;

constexpr std::uint8_t FILE_PAD_BYTE = 0;

constexpr std::uint32_t ROUNDING_OFFSET = 0x80;

constexpr std::uint32_t LUMA_FLOOR = 0x10;

constexpr std::uint32_t CHROMA_FLIP = 0x80;

std::uint32_t swapped_red_and_blue(std::uint32_t value) {
    auto result = value & 0xff00ff00u;
    result = (result & ~(0xffu << 16)) | ((value & 0xffu) << 16);
    result = (result & ~0xffu) | ((value >> 16) & 0xffu);
    return result;
}

std::uint32_t opaque(std::uint32_t value) {
    engine::PackedColor color = {.channels = value};
    color.set_alpha(static_cast<std::uint8_t>(0xffu));
    return color.channels;
}

std::uint8_t jpeg_quality_byte(float quality) {
    auto const scaled = (1.0f - quality) * 255.0f;
    auto const adjustment = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    auto value = static_cast<std::int32_t>(scaled + adjustment);
    value = value < JPEG_QUALITY_MAXIMUM ? value : JPEG_QUALITY_MAXIMUM;
    value = value > 0 ? value : 0;
    return static_cast<std::uint8_t>(value);
}
}

EncodeJob::~EncodeJob() = default;

void EncodeJob::run() {
    auto* const source = pixels.get();
    if (source == nullptr) {
        return;
    }
    encoded.clear();
    switch (frame_format) {
    case FrameFormat::bitmap_rows: {
        if (height < 1) {
            return;
        }
        auto const swap = swapped_channels;
        auto const row_width = static_cast<std::int64_t>(width);
        auto const padding = width & 3;
        auto const row_count = static_cast<std::int64_t>(height);
        for (std::int64_t row = 0; row != row_count; ++row) {
            if (width >= 1) {
                for (std::int64_t column = 0; column != static_cast<std::int64_t>(static_cast<std::uint32_t>(width)); ++column) {
                    auto value = source[row * row_width + column];
                    if (swap != 0) {
                        value = swapped_red_and_blue(value);
                    }
                    encoded.push_back(static_cast<std::uint8_t>(value >> 16));
                    encoded.push_back(static_cast<std::uint8_t>(value >> 8));
                    encoded.push_back(static_cast<std::uint8_t>(value));
                }
            }
            if (padding != 0) {
                encoded.push_back(FILE_PAD_BYTE);
                if (padding != 1) {
                    encoded.push_back(FILE_PAD_BYTE);
                    if (padding != 2) {
                        encoded.push_back(FILE_PAD_BYTE);
                    }
                }
            }
        }
        return;
    }
    case FrameFormat::jpeg: {
        auto const quality = jpeg_quality_byte(jpeg_quality);
        auto const swap = swapped_channels;
        if (interlace_mode == VideoInterlaceMode::progressive) {
            auto bitmap = engine::create_bitmap();
            bitmap->set_size({.width = width, .height = height});
            if (height >= 1 && width >= 1) {
                auto const row_pixels = static_cast<std::size_t>(static_cast<std::uint32_t>(width));
                auto const* row_source = source;
                for (std::int64_t row = 0; row != static_cast<std::int64_t>(height); ++row) {
                    for (std::int64_t column = 0; column != static_cast<std::int64_t>(width); ++column) {
                        auto value = opaque(row_source[column]);
                        if (swap != 0) {
                            value = swapped_red_and_blue(value);
                        }
                        bitmap->pixels[row * bitmap->size.width + column] = value;
                    }
                    row_source += row_pixels;
                }
            }
            write_jpeg_frame(encoded, bitmap.get(), quality, 0);
            bitmap.reset();
        } else {
            engine::IntrusivePointer<engine::Bitmap> fields[2];
            auto const frame_width = width;
            auto const frame_height = height;
            auto const half_height = frame_height / 2;
            for (auto& field : fields) {
                field = engine::create_bitmap();
                field->set_size({.width = frame_width, .height = half_height});
                field = engine::create_bitmap();
                field->set_size({.width = frame_width, .height = half_height});
            }
            if (frame_height > 1 && frame_width >= 1) {
                std::int32_t source_index = 0;
                auto const* odd_row = source + static_cast<std::int64_t>(frame_width);
                for (std::int64_t row = 0; row != static_cast<std::int64_t>(static_cast<std::uint32_t>(half_height)); ++row) {
                    auto const* even_row = source + source_index;
                    for (std::int64_t column = 0; column != static_cast<std::int64_t>(frame_width); ++column) {
                        auto value = opaque(even_row[column]);
                        if (swap != 0) {
                            value = swapped_red_and_blue(value);
                        }
                        fields[0]->pixels[row * fields[0]->size.width + column] = value;
                    }
                    for (std::int64_t column = 0; column != static_cast<std::int64_t>(frame_width); ++column) {
                        auto value = opaque(odd_row[column]);
                        if (swap != 0) {
                            value = swapped_red_and_blue(value);
                        }
                        fields[1]->pixels[row * fields[1]->size.width + column] = value;
                    }
                    source_index += frame_width * 2;
                    odd_row += static_cast<std::int64_t>(frame_width) * 2;
                }
            }
            if (interlace_mode == VideoInterlaceMode::upper_field_first) {
                std::swap(fields[0], fields[1]);
            }
            for (std::int32_t index = 0; index != 2; ++index) {
                write_jpeg_frame(encoded, fields[index].get(), quality, index + 1);
            }
        }
        if ((encoded.size() & 1) != 0) {
            encoded.push_back(FILE_PAD_BYTE);
        }
        return;
    }
    case FrameFormat::png: {
        if (png_state == nullptr) {
            png_state = std::make_unique<engine::PNG::SaveState>();
        }
        engine::IntrusivePointer<engine::File> file;
        {
            engine::FilePath path;
            file = engine::intern::create_memory_file(path, 0, &encoded, true);
        }
        file->open_for_writing();
        if (swapped_channels) {
            auto const count = static_cast<std::int64_t>(width) * static_cast<std::int64_t>(height);
            for (std::int64_t index = 0; index != count; ++index) {
                source[index] = swapped_red_and_blue(source[index]);
            }
        }
        engine::PNG::SaveOptions const options = {.run_length_only = true, .minimum_sum_heuristic = false};
        png_state->write_image(file.get(), reinterpret_cast<std::uint8_t const*>(source), {.width = width, .height = height}, nullptr, engine::BitmapSaveLayout::rgb,
                          0x1a, &options);
        file->close();
        return;
    }
    case FrameFormat::yuv422: {
        if ((width & 1) != 0) {
            return;
        }
        auto const frame_height = height;
        auto const byte_count = (width * frame_height) << 1;
        if (byte_count != 0) {
            encoded.resize(static_cast<std::size_t>(static_cast<std::int64_t>(byte_count)));
        }
        if (frame_height < 1) {
            return;
        }
        auto* destination = encoded.data();
        for (std::int32_t row = 0, offset = -1; row < frame_height; ++row, --offset) {
            if (width < 1) {
                continue;
            }
            auto const source_row = static_cast<std::uint32_t>(frame_height + offset);
            for (std::int32_t column = 0; column < width; column += 2) {
                auto const* const pair = source + static_cast<std::int32_t>(source_row * static_cast<std::uint32_t>(width) + static_cast<std::uint32_t>(column));
                engine::PackedColor const first{.channels = pair[0]};
                std::uint32_t const first_red = first.red();
                std::uint32_t const first_green = first.green();
                std::uint32_t const first_blue = first.blue();
                auto const first_luma = ((first_green + (first_green << 7u)) + first_red * 0x42u + first_blue * 0x19u + ROUNDING_OFFSET) >> 8;
                auto const blue_difference = (first_red * 0xffdau + first_green * 0xffb6u + first_blue * 0x70u + ROUNDING_OFFSET) >> 8;
                destination[0] = static_cast<std::uint8_t>(blue_difference ^ CHROMA_FLIP);
                destination[1] = static_cast<std::uint8_t>(first_luma + LUMA_FLOOR);
                engine::PackedColor const second{.channels = pair[1]};
                std::uint32_t const second_red = second.red();
                std::uint32_t const second_green = second.green();
                std::uint32_t const second_blue = second.blue();
                auto const second_luma = ((second_green + (second_green << 7u)) + second_red * 0x42u + second_blue * 0x19u + ROUNDING_OFFSET) >> 8;
                auto const red_difference = (second_red * 0x70u + second_green * 0xffa2u + second_blue * 0xffeeu + ROUNDING_OFFSET) >> 8;
                destination[2] = static_cast<std::uint8_t>(red_difference ^ CHROMA_FLIP);
                destination[3] = static_cast<std::uint8_t>(second_luma + LUMA_FLOOR);
                destination += 4;
            }
        }
        return;
    }
    default: {
        auto const row_bytes = static_cast<std::int64_t>(width) * 3;
        std::uint8_t* line = nullptr;
        if (width != 0) {
            line = static_cast<std::uint8_t*>(engine::allocate_aligned_memory(static_cast<std::size_t>(row_bytes)));
        }
        {
            engine::IntrusivePointer<engine::File> file;
            {
                engine::FilePath path;
                file = engine::intern::create_memory_file(path, 0, &encoded, true);
            }
            file->open_for_writing();
            auto row_index = height;
            if (row_index >= 1) {
                auto source_row = row_index - 1;
                while (true) {
                    auto const pixel_width = width;
                    if (swapped_channels) {
                        if (pixel_width >= 1) {
                            auto const* pixel = source + static_cast<std::int64_t>(pixel_width) * source_row;
                            auto* destination = line;
                            for (std::int64_t column = 0; column < width; ++column) {
                                engine::PackedColor const color{.channels = *pixel};
                                destination[0] = color.blue();
                                destination[1] = color.green();
                                destination[2] = color.red();
                                destination += 3;
                                ++pixel;
                            }
                        }
                    } else if (pixel_width >= 1) {
                        auto const* pixel = source + static_cast<std::int64_t>(pixel_width) * source_row;
                        auto* destination = line;
                        for (std::int64_t column = 0; column < width; ++column) {
                            engine::PackedColor const color{.channels = *pixel};
                            destination[0] = color.red();
                            destination[1] = color.green();
                            destination[2] = color.blue();
                            destination += 3;
                            ++pixel;
                        }
                    }
                    file->write(line, 1, static_cast<std::size_t>(row_bytes));
                    if ((row_bytes & 1) != 0) {
                        file->write_byte(0);
                    }
                    auto const next_row = row_index - 1;
                    source_row -= 1;
                    auto const finished = row_index <= 1;
                    row_index = next_row;
                    if (finished) {
                        break;
                    }
                }
            }
            file->close();
        }
        if (line != nullptr) {
            engine::free_aligned_memory(line);
        }
        return;
    }
    }
}
}
