#include "engine/gui/freetype_library.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/gui/font_face.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <freetype/ftlcdfil.h>
#include <memory>
#include <new>
#include <utility>

namespace engine::gui {

namespace {

constexpr std::array<std::uint8_t, 5> LCD_FILTER_WEIGHTS = {0x06, 0x48, 0x64, 0x48, 0x06};

struct LoadedResources {
    std::unique_ptr<std::uint8_t[]> data;
    FT_Face face = nullptr;

    LoadedResources() = default;
    LoadedResources(LoadedResources const&) = delete;
    LoadedResources& operator=(LoadedResources const&) = delete;

    ~LoadedResources() {
        if (face != nullptr) {
            FT_Done_Face(face);
        }
    }
};

}

FreeTypeLibrary::FreeTypeLibrary(FontLcdMode mode) : lcd_mode(mode) {
    auto error = FT_Init_FreeType(&library);
    if (error != 0) {
        log_error("Cannot init FreeType: %d\n", error);
        return;
    }
    if (lcd_mode == FontLcdMode::none) {
        return;
    }
    error = FT_Library_SetLcdFilter(library, FT_LCD_FILTER_LIGHT);
    if (error != 0) {
        log_error("FreeType: cannot set LCD filter: ");
        if (error == FT_Err_Unimplemented_Feature) {
            log_error("not implemented\n");
            return;
        }
        log_error("%d\n", error);
        return;
    }
    auto weights = LCD_FILTER_WEIGHTS;
    error = FT_Library_SetLcdFilterWeights(library, weights.data());
    if (error == 0) {
        return;
    }
    log_error("FreeType: cannot set LCD filter weights: ");
    if (error == FT_Err_Unimplemented_Feature) {
        log_leveled(LogLevel::error, "%s\n", "not implemented");
        return;
    }
    log_error("%d\n", error);
}

FreeTypeLibrary::~FreeTypeLibrary() {
    auto* record = std::exchange(library, nullptr);
    if (record != nullptr) {
        FT_Done_FreeType(record);
    }
    ASSERT(static_cast<std::size_t>(lcd_mode) < FREE_TYPE_LIBRARY_COUNT);
}

std::shared_ptr<FontFace> FreeTypeLibrary::load_face(JobState& job, File* file, std::int32_t pixel_size, bool antialiasing,
                                                      bool no_lcd_smoothing) {
    std::shared_ptr<FontFace> result;
    if (library == nullptr) {
        return result;
    }
    auto saw_expired = false;
    for (auto const& entry : faces) {
        auto candidate = entry.lock();
        if (candidate == nullptr) {
            saw_expired = true;
            continue;
        }
        if (candidate->path.text == file->path().text && candidate->pixel_size == pixel_size &&
            candidate->antialiasing == antialiasing && candidate->no_lcd_smoothing == no_lcd_smoothing) {
            result = std::move(candidate);
            break;
        }
    }
    if (saw_expired) {
        std::erase_if(faces, is_expired);
    }
    if (result != nullptr) {
        return result;
    }
    if (!file->open_for_reading()) {
        job.add_path_error_formatted(file->path(), "Cannot load font: Cannot open or read file");
        return result;
    }
    LoadedResources loaded;
    auto size = static_cast<std::size_t>(file->size());
    if (size != 0) {
        loaded.data = std::make_unique_for_overwrite<std::uint8_t[]>(size);
        if (file->read(loaded.data.get(), 1, size) != size) {
            loaded.data.reset();
            size = 0;
        }
    }
    file->close();
    if (loaded.data == nullptr) {
        job.add_path_error_formatted(file->path(), "Cannot load font: Cannot open or read file");
        return result;
    }
    auto const error = FT_New_Memory_Face(library, loaded.data.get(), static_cast<FT_Long>(size), 0, &loaded.face);
    if (error == FT_Err_Unknown_File_Format) {
        job.add_path_error_formatted(file->path(), "Cannot load font: Unknown file format");
        return result;
    }
    if (error != 0) {
        job.add_path_error_formatted(file->path(), "Cannot load font: Code %d", error);
        return result;
    }
    auto const lcd = (antialiasing && no_lcd_smoothing) ? FontLcdMode::none : lcd_mode;
    auto owner = self.lock();
    if (owner == nullptr) {
        throw std::bad_weak_ptr();
    }
    result = std::make_shared<FontFace>(owner, loaded.face, loaded.data, size, lcd, pixel_size, antialiasing, no_lcd_smoothing, file->path());
    faces.emplace_back(result);
    return result;
}

std::array<std::weak_ptr<FreeTypeLibrary>, FREE_TYPE_LIBRARY_COUNT>& free_type_libraries() {
    static std::array<std::weak_ptr<FreeTypeLibrary>, FREE_TYPE_LIBRARY_COUNT> libraries;
    return libraries;
}

}
