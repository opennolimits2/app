#pragma once

#include "engine/dbo_format.hpp"
#include "engine/file.hpp"
#include "engine/file_decode_exception.hpp"
#include "engine/model_loader.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::dboformat {
struct Frame;

struct Loader {
    struct dboexception : FileDecodeException {
        using FileDecodeException::FileDecodeException;
    };

    [[noreturn]] static void throw_exception(char const* message);
    std::uint32_t read_dword(File* file) const;
    std::uint32_t read_byte(File* file) const;
    float read_float(File* file) const;
    void skip_bytes(File* file, std::uint32_t size) const;
    void read_bytes(File* file, void* buffer, std::uint32_t size) const;
    void read_transformation(File* file, std::array<float, 16>* transformation) const;
    void read_bounds(File* file, std::array<float, 17>* bounds) const;
    void read_frame(File* file, std::unique_ptr<Frame>* destination) const;
    void read_mesh(File* file, std::unique_ptr<Mesh>* destination) const;
    void read_textures(File* file, std::uint32_t count, std::vector<Texture>* textures) const;
    void read_multi_materials(File* file, std::uint32_t count, std::vector<MultiMaterial>* multi_materials) const;
    void read_text(File* file, std::string* text) const;
    DboReference read(ModelLoader* loader, JobState* job, File* file) const;
};
}
