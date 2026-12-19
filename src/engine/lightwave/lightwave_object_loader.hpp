#pragma once

#include "engine/file.hpp"
#include "engine/file_decode_exception.hpp"
#include "engine/lightwave/layer_lwo2.hpp"
#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/object_lwo2.hpp"
#include "engine/lightwave/point_list_lwo2.hpp"
#include "engine/lightwave/surface_lwo2.hpp"
#include "engine/model_loader.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

namespace engine {
struct JobState;
struct LightwaveScene;
}

namespace engine::lightwave {
struct LWFileReadException : FileDecodeException {
    using FileDecodeException::FileDecodeException;
};

[[noreturn]] void throw_file_read_exception();
[[noreturn]] void throw_file_read_exception(std::string&& message);

using ObjectReference = std::unique_ptr<Object_LWO2>;

struct LoadOptions {
    bool verbose = false;

    std::unique_ptr<Object_LWO2> load_object(JobState* job_state, File& file) const;
    std::unique_ptr<LightwaveScene> load_scene(JobState* job, File& file) const;
};

struct LightwaveLoader {
    ModelLoader model_loader;

    std::int64_t read_layer(File& file, Object_LWO2* object, Layer_LWO2** layer, std::int32_t size) const;
    std::int64_t read_points(File& file, PointList_LWO2* points, std::int32_t size) const;
    std::int64_t read_polygons(File& file, PolygonList_LWO2* polygons, std::int32_t size) const;
    std::int64_t read_texture_map(File& file, std::uint16_t size, Vector3<float>& center, Vector3<float>& extent, Vector3<float>& rotation) const;
    std::int64_t read_surface_block(File& file, Surface_LWO2* surface, std::uint16_t size) const;
    std::int64_t read_surface(File& file, Object_LWO2* object, std::int32_t size) const;
    std::int64_t read_tags(File& file, std::vector<std::string>& tags, std::int32_t size) const;
    std::int64_t read_polygon_tags(File& file, Object_LWO2* object, PolygonList_LWO2* polygons, std::vector<std::string> const& tags,
                                   std::int32_t size) const;
    std::int64_t read_vertex_map(File& file, Object_LWO2* object, PointList_LWO2* points, std::int64_t size) const;
    std::int64_t read_discontinuous_vertex_map(File& file, Object_LWO2* object, PolygonList_LWO2* polygons, std::int64_t size) const;
    std::int64_t read_clip(File& file, Object_LWO2* object, std::uint32_t size) const;
    void read_chunks(File& file, Object_LWO2* object, std::int32_t size) const;
    ObjectReference load(JobState* job_state, File& file);

private:
    static void skip_pad_byte(File& file, std::int64_t size);
    static std::uint32_t read_chunk_id(File& file);
    static std::uint16_t read_short(File& file);
    static float read_float(File& file);
    static void seek_or_throw(File& file, std::int64_t offset, SeekOrigin origin);
    static void read_vector(File& file, Vector3<float>& vector);
    static std::int32_t read_name(File& file, std::string& name);
    static std::int32_t read_index(File& file, std::int32_t& index);
};
}
