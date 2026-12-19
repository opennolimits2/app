#pragma once

#include "engine/dbo_format.hpp"
#include "engine/file_decode_exception.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"

#include <cstddef>
#include <cstdint>
#include <typeinfo>

namespace engine {
struct JobState;

struct DboModelOptions {
    bool recompute_missing_normals;
    bool read_back_vertices;
    bool pack_vertex_attribute;
    bool alpha_from_vector_length;
    bool alpha_blended_transparency;
};

struct MeshConversionDBO {
    struct ImportException : FileDecodeException {
        using FileDecodeException::FileDecodeException;
    };

    [[noreturn]] static void throw_import_exception(char const* message);
};

}
