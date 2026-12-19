#include "engine/lightwave/lightwave_object_loader.hpp"

#include "engine/file_decode_exception.hpp"
#include "engine/job_state.hpp"
#include "engine/lightwave/lightwave_chunk_id.hpp"
#include "engine/log_function.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::lightwave {
std::uint32_t LightwaveLoader::read_chunk_id(File& file) {
    std::uint32_t value = 0;
    if (!file.read_uint32_big_endian(value)) {
        throw_file_read_exception();
    }
    return value;
}

std::uint16_t LightwaveLoader::read_short(File& file) {
    std::uint16_t value = 0;
    if (!file.read_uint16_big_endian(value)) {
        throw_file_read_exception();
    }
    return value;
}

float LightwaveLoader::read_float(File& file) {
    float value = 0;
    if (!file.read_float_big_endian(value)) {
        throw_file_read_exception();
    }
    return value;
}

void LightwaveLoader::seek_or_throw(File& file, std::int64_t offset, SeekOrigin origin) {
    if (!file.seek(offset, origin)) {
        throw_file_read_exception();
    }
}

namespace {
constexpr std::uint32_t FORM_ID = chunk_id("FORM");

constexpr std::int64_t FORM_HEADER_SIZE = 8;

constexpr std::uint32_t FORM_TYPE_SIZE = 4;
}

void LightwaveLoader::skip_pad_byte(File& file, std::int64_t size) {
    if ((size & 1) != 0) {
        seek_or_throw(file, 1, SeekOrigin::current);
    }
}

void LightwaveLoader::read_vector(File& file, Vector3<float>& vector) {
    if (!file.read_float_big_endian(vector.x) || !file.read_float_big_endian(vector.y) || !file.read_float_big_endian(vector.z)) {
        throw_file_read_exception();
    }
}

std::int32_t LightwaveLoader::read_name(File& file, std::string& name) {
    name.clear();
    std::int32_t length = 0;
    for (;;) {
        auto const character = file.read_byte();
        if (character == -1) {
            throw_file_read_exception();
        }
        ++length;
        if (character == 0) {
            break;
        }
        name.push_back(static_cast<char>(character));
        if ((character & 0xff) == 0) {
            break;
        }
    }
    if ((length & 1) == 0) {
        return length;
    }
    seek_or_throw(file, 1, SeekOrigin::current);
    return length + 1;
}

std::int32_t LightwaveLoader::read_index(File& file, std::int32_t& index) {
    auto const first = read_short(file);
    if ((first >> 8) < 0xff) {
        index = first;
        return 2;
    }
    auto const second = read_short(file);
    index = static_cast<std::int32_t>(second | ((first & 0xffu) << 16));
    return 4;
}

std::int64_t LightwaveLoader::read_layer(File& file, Object_LWO2* object, Layer_LWO2** layer, std::int32_t size) const {
    std::string name;
    auto const number = read_short(file);
    read_short(file);
    Vector3<float> pivot;
    read_vector(file, pivot);
    auto const name_length = read_name(file, name);
    std::uint16_t parent = 0xffff;
    if (name_length + 16 <= size - 2) {
        parent = read_short(file);
    }
    model_loader.log("Layer %d \"%s\"", static_cast<std::int32_t>(number), name.c_str());
    *layer = object->layer(number);
    (*layer)->set_name(name);
    (*layer)->pivot = pivot;
    (*layer)->parent = parent;
    skip_pad_byte(file, size);
    return file.tell();
}

std::int64_t LightwaveLoader::read_points(File& file, PointList_LWO2* points, std::int32_t size) const {
    auto const count = size / 12;
    points->resize(count);
    if (size >= 12) {
        for (std::int32_t index = 0; index < count; ++index) {
            read_vector(file, points->points[index]);
        }
    }
    auto const remainder = static_cast<std::uint32_t>(size - count * 12);
    if (remainder != 0) {
        seek_or_throw(file, remainder, SeekOrigin::current);
    }
    skip_pad_byte(file, size);
    return file.tell();
}

std::int64_t LightwaveLoader::read_polygons(File& file, PolygonList_LWO2* polygons, std::int32_t size) const {
    auto const type = read_chunk_id(file);
    if (type != chunk_id("FACE")) {
        model_loader.log("unsupported POLS Chunk found");
        seek_or_throw(file, size - 4, SeekOrigin::current);
        skip_pad_byte(file, size);
        return file.tell();
    }
    model_loader.log("POLS (FACE) Chunk found");
    for (std::int32_t position = 4; position < size;) {
        auto const header = read_short(file);
        position += 2;
        auto const vertex_count = header & 0x3ff;
        auto polygon = Polygon_LWO2::create(vertex_count);
        for (std::int32_t vertex = 0; vertex < vertex_count; ++vertex) {
            std::int32_t index = 0;
            position += read_index(file, index);
            polygon->vertices[vertex] = static_cast<std::uint32_t>(index);
        }
        polygons->polygons.push_back(std::move(polygon));
    }
    skip_pad_byte(file, size);
    return file.tell();
}

std::int64_t LightwaveLoader::read_texture_map(File& file, std::uint16_t size, Vector3<float>& center, Vector3<float>& extent,
                                               Vector3<float>& rotation) const {
    std::int64_t remaining = static_cast<std::uint16_t>(size + (size & 1));
    if (remaining >= 6) {
        do {
            auto const id = read_chunk_id(file);
            auto const sub_size = read_short(file);
            std::int64_t const padded = static_cast<std::uint16_t>(sub_size + (sub_size & 1));
            if (id == chunk_id("SIZE")) {
                read_vector(file, extent);
                seek_or_throw(file, padded - 12, SeekOrigin::current);
            } else if (id == chunk_id("ROTA")) {
                read_vector(file, rotation);
                seek_or_throw(file, padded - 12, SeekOrigin::current);
            } else if (id == chunk_id("CNTR")) {
                read_vector(file, center);
                seek_or_throw(file, padded - 12, SeekOrigin::current);
            } else {
                seek_or_throw(file, padded, SeekOrigin::current);
            }
            remaining = remaining - 6 - padded;
        } while (remaining > 5);
    }
    seek_or_throw(file, remaining, SeekOrigin::current);
    return file.tell();
}

std::int64_t LightwaveLoader::read_surface_block(File& file, Surface_LWO2* surface, std::uint16_t size) const {
    std::string ordinal;
    std::string uv_map;
    std::int32_t image = -1;
    Vector3<float> center;
    Vector3<float> extent = {.x = 1, .y = 1, .z = 1};
    Vector3<float> rotation;
    auto const start = file.tell();
    if (size <= 5) {
        throw_file_read_exception();
    }
    auto const header = read_chunk_id(file);
    read_short(file);
    auto const ordinal_length = read_name(file, ordinal);
    if (header == chunk_id("IMAP")) {
        std::int64_t remaining = static_cast<std::int64_t>(size) - 6 - ordinal_length;
        if (remaining >= 6) {
            std::uint32_t channel = 0;
            std::uint32_t axis = 0;
            std::uint32_t projection = 0;
            std::uint32_t enabled = 1;
            std::uint16_t opacity_type = 7;
            float opacity = 1;
            float wrap_width = 1;
            float wrap_height = 1;
            do {
                auto const id = read_chunk_id(file);
                auto const sub_size = read_short(file);
                auto const after_header = remaining - 6;
                std::int32_t envelope = 0;
                switch (id) {
                case chunk_id("OPAC"):
                    opacity_type = read_short(file);
                    opacity = read_float(file);
                    remaining = remaining - read_index(file, envelope) - 12;
                    break;
                case chunk_id("VMAP"):
                    remaining = after_header - read_name(file, uv_map);
                    break;
                case chunk_id("WRPH"):
                    wrap_height = read_float(file);
                    remaining = remaining - read_index(file, envelope) - 10;
                    break;
                case chunk_id("WRPW"):
                    wrap_width = read_float(file);
                    remaining = remaining - read_index(file, envelope) - 10;
                    break;
                case chunk_id("AXIS"):
                    axis = read_short(file) & 0xffu;
                    remaining -= 8;
                    break;
                case chunk_id("CHAN"):
                    channel = read_chunk_id(file);
                    remaining -= 10;
                    break;
                case chunk_id("PROJ"):
                    projection = read_short(file) & 0xffu;
                    remaining -= 8;
                    break;
                case chunk_id("TMAP"):
                    read_texture_map(file, sub_size, center, extent, rotation);
                    remaining = after_header - sub_size;
                    break;
                case chunk_id("ENAB"):
                    enabled = read_short(file) != 0;
                    remaining -= 8;
                    break;
                case chunk_id("IMAG"):
                    remaining = after_header - read_index(file, image);
                    break;
                default: {
                    std::uint64_t const padded = static_cast<std::uint16_t>(sub_size + (sub_size & 1));
                    if (static_cast<std::uint64_t>(after_header) < padded) {
                        throw_file_read_exception();
                    }
                    remaining = static_cast<std::int64_t>(static_cast<std::uint64_t>(after_header) - padded);
                    seek_or_throw(file, static_cast<std::int64_t>(padded), SeekOrigin::current);
                    break;
                }
                }
            } while (remaining > 5);
            auto const create_block = [&] {
                return IMAPSurfaceBlock_LWO2::create(ordinal, (enabled & 1) != 0, static_cast<OpacityType_LWO2>(opacity_type), image,
                                                     static_cast<ImageProjection_LWO2>(projection), static_cast<ProjectionAxis_LWO2>(axis), center, extent, rotation,
                                                     uv_map, opacity, wrap_width, wrap_height);
            };
            if (channel == chunk_id("BUMP")) {
                surface->bump_blocks.push_back(create_block());
            } else if (channel == chunk_id("DIFF")) {
                surface->diffuse_blocks.push_back(create_block());
            } else if (channel == chunk_id("COLR")) {
                surface->color_blocks.push_back(create_block());
            }
        }
    }
    seek_or_throw(file, start + static_cast<std::uint16_t>(size + (size & 1)), SeekOrigin::begin);
    return file.tell();
}

std::int64_t LightwaveLoader::read_surface(File& file, Object_LWO2* object, std::int32_t size) const {
    std::string name;
    std::string source;
    std::string vertex_color_map;
    Vector3<float> color = {.x = 1, .y = 1, .z = 1};
    std::int32_t reflection_image = 0;
    std::int32_t envelope = 0;
    auto const start = file.tell();
    read_name(file, name);
    read_name(file, source);
    auto* surface = object->surface(name, true);
    auto* parent = object->surface(source, false);
    surface->set_source(source);
    if (parent != nullptr && parent != surface) {
        surface->color = parent->color;
        surface->double_sided = parent->double_sided;
        surface->smoothing_angle = parent->smoothing_angle;
        surface->diffuse = parent->diffuse;
        surface->specular = parent->specular;
        surface->glossiness = parent->glossiness;
        surface->transparency = parent->transparency;
    }
    std::int64_t const length = size;
    for (auto position = file.tell(); position - start < length;) {
        auto const id = read_chunk_id(file);
        auto const sub_size = read_short(file);
        switch (id) {
        case chunk_id("COLR"):
            read_vector(file, color);
            position = position + read_index(file, envelope) + 18;
            surface->color = color;
            break;
        case chunk_id("DIFF"):
            surface->diffuse = read_float(file);
            position = position + read_index(file, envelope) + 10;
            break;
        case chunk_id("SPEC"):
            surface->specular = read_float(file);
            position = position + read_index(file, envelope) + 10;
            break;
        case chunk_id("GLOS"):
            surface->glossiness = read_float(file);
            position = position + read_index(file, envelope) + 10;
            break;
        case chunk_id("REFL"):
            surface->reflection = read_float(file);
            position = position + read_index(file, envelope) + 10;
            break;
        case chunk_id("TRAN"):
            surface->transparency = read_float(file);
            position = position + read_index(file, envelope) + 10;
            break;
        case chunk_id("BUMP"):
            surface->bump = read_float(file);
            position = position + read_index(file, envelope) + 10;
            break;
        case chunk_id("SMAN"):
            surface->smoothing_angle = read_float(file);
            position += 10;
            break;
        case chunk_id("SIDE"):
            surface->double_sided = read_short(file) == 3;
            position += 8;
            break;
        case chunk_id("RFOP"):
            surface->reflection_options = read_short(file);
            position += 8;
            break;
        case chunk_id("RIMG"):
            position = position + 6 + read_index(file, reflection_image);
            surface->reflection_image = reflection_image;
            break;
        case chunk_id("VCOL"): {
            auto const intensity = read_float(file);
            auto const envelope_length = read_index(file, envelope);
            auto const type = read_chunk_id(file);
            auto const map_length = read_name(file, vertex_color_map);
            surface->set_vertex_color(type == chunk_id("RGBA"), vertex_color_map, intensity);
            position = position + envelope_length + map_length + 14;
            break;
        }
        case chunk_id("BLOK"):
            position = read_surface_block(file, surface, sub_size);
            break;
        default:
            seek_or_throw(file, static_cast<std::int64_t>(sub_size) + (sub_size & 1), SeekOrigin::current);
            position = file.tell();
            break;
        }
    }
    skip_pad_byte(file, size);
    return file.tell();
}

std::int64_t LightwaveLoader::read_tags(File& file, std::vector<std::string>& tags, std::int32_t size) const {
    tags.clear();
    std::string name;
    auto const start = file.tell();
    if (size >= 1) {
        std::int64_t const length = size;
        auto position = start;
        do {
            auto const name_length = read_name(file, name);
            tags.push_back(name);
            position += name_length;
        } while (position - start < length);
    }
    skip_pad_byte(file, size);
    return file.tell();
}

std::int64_t LightwaveLoader::read_polygon_tags(File& file, Object_LWO2* object, PolygonList_LWO2* polygons, std::vector<std::string> const& tags,
                                                std::int32_t size) const {
    auto const type = read_chunk_id(file);
    auto remaining = size - 4;
    if (type != chunk_id("SURF")) {
        seek_or_throw(file, remaining, SeekOrigin::current);
        skip_pad_byte(file, size);
        return file.tell();
    }
    model_loader.log("    SURF found");
    if (size >= 5) {
        do {
            std::int32_t polygon_index = -1;
            auto const index_length = read_index(file, polygon_index);
            auto const tag = read_short(file);
            if (tag < tags.size()) {
                auto* surface = object->surface(tags[tag], true);
                if (polygon_index >= 0 && polygon_index < static_cast<std::int32_t>(polygons->polygons.size())) {
                    polygons->polygons[static_cast<std::size_t>(polygon_index)]->surface = surface;
                }
            }
            remaining = remaining - index_length - 2;
        } while (remaining > 0);
    }
    skip_pad_byte(file, size);
    return file.tell();
}

std::int64_t LightwaveLoader::read_vertex_map(File& file, Object_LWO2* object, PointList_LWO2* points, std::int64_t size) const {
    auto const start = file.tell();
    std::string name;
    auto const type = read_chunk_id(file);
    auto const dimension = read_short(file);
    auto const name_length = read_name(file, name);
    auto remaining = size - name_length - 6;
    auto const point_count = points->count;
    if (type == chunk_id("TXUV") && dimension == 2) {
        model_loader.log("UV vertex map found: %s", name.c_str());
        auto* map = object->add_uv_map(points, name);
        if (remaining >= 10) {
            do {
                std::int32_t index = -1;
                auto const index_length = read_index(file, index);
                if (index >= 0 && index < point_count) {
                    auto& values = map->values;
                    values[index].u = read_float(file);
                    values[index].v = read_float(file);
                    values[index].assigned = true;
                } else {
                    seek_or_throw(file, 8, SeekOrigin::current);
                }
                remaining = remaining - index_length - 8;
            } while (remaining > 9);
        }
    } else if (type == chunk_id("RGB ") && dimension == 3) {
        model_loader.log("RGB vertex map found");
        auto* map = object->add_rgb_map(points, name);
        if (remaining >= 14) {
            do {
                std::int32_t index = -1;
                auto const index_length = read_index(file, index);
                if (index >= 0 && index < point_count) {
                    auto& values = map->values;
                    values[index].red = read_float(file);
                    values[index].green = read_float(file);
                    values[index].blue = read_float(file);
                    values[index].assigned = true;
                } else {
                    log_at_level(LogLevel::verbose)("Invalid point index found!\n");
                    seek_or_throw(file, 12, SeekOrigin::current);
                }
                remaining = remaining - index_length - 12;
            } while (remaining > 13);
        }
    } else if (type == chunk_id("RGBA") && dimension == 4) {
        model_loader.log("RGBA vertex map found: %s", name.c_str());
        auto* map = object->add_rgba_map(points, name);
        if (remaining >= 18) {
            do {
                std::int32_t index = -1;
                auto const index_length = read_index(file, index);
                if (index >= 0 && index < point_count) {
                    auto& values = map->values;
                    values[index].red = read_float(file);
                    values[index].green = read_float(file);
                    values[index].blue = read_float(file);
                    values[index].alpha = read_float(file);
                    values[index].assigned = true;
                } else {
                    seek_or_throw(file, 16, SeekOrigin::current);
                }
                remaining = remaining - index_length - 16;
            } while (remaining > 17);
        }
    } else if (type == chunk_id("WGHT") && dimension == 1) {
        model_loader.log("WGHT vertex map found: %s", name.c_str());
        auto* map = object->add_weight_map(points, name);
        if (remaining >= 6) {
            do {
                std::int32_t index = -1;
                auto const index_length = read_index(file, index);
                if (index >= 0 && index < point_count) {
                    auto& values = map->values;
                    values[index] = read_float(file);
                } else {
                    seek_or_throw(file, 4, SeekOrigin::current);
                }
                remaining = remaining - index_length - 4;
            } while (remaining > 5);
        }
    }
    seek_or_throw(file, start + (size + (size & 1)), SeekOrigin::begin);
    return file.tell();
}

std::int64_t LightwaveLoader::read_discontinuous_vertex_map(File& file, Object_LWO2* object, PolygonList_LWO2* polygons, std::int64_t size) const {
    auto const start = file.tell();
    std::string name;
    auto const type = read_chunk_id(file);
    auto const dimension = read_short(file);
    auto const name_length = read_name(file, name);
    if (type == chunk_id("TXUV") && dimension == 2) {
        model_loader.log("discontinuous UV vertex map found");
        auto* map = object->add_discontinuous_uv_map(polygons, name);
        auto remaining = size - name_length - 6;
        if (remaining >= 12) {
            do {
                auto& value = map->add_value();
                value.polygon = -1;
                value.point = -1;
                auto const point_length = read_index(file, value.point);
                auto const polygon_length = read_index(file, value.polygon);
                value.u = read_float(file);
                value.v = read_float(file);
                remaining = remaining - polygon_length - point_length - 8;
            } while (remaining > 11);
        }
    }
    seek_or_throw(file, start + (size + (size & 1)), SeekOrigin::begin);
    return file.tell();
}

std::int64_t LightwaveLoader::read_clip(File& file, Object_LWO2* object, std::uint32_t size) const {
    std::string file_name;
    auto const start = file.tell();
    auto const index = read_chunk_id(file);
    auto const type = read_chunk_id(file);
    if (type == chunk_id("STIL")) {
        model_loader.log("STIL");
        read_short(file);
        read_name(file, file_name);
        object->clips.push_back(std::make_unique<StillClip_LWO2>(static_cast<std::int32_t>(index), file_name));
    }
    seek_or_throw(file, start + static_cast<std::uint32_t>(size + (size & 1)), SeekOrigin::begin);
    return file.tell();
}

void LightwaveLoader::read_chunks(File& file, Object_LWO2* object, std::int32_t size) const {
    auto const start = file.tell();
    std::vector<std::string> tags;
    auto* layer = object->layer(0);
    if (size < 1) {
        return;
    }
    std::int64_t const length = size;
    PolygonList_LWO2* polygons = nullptr;
    PointList_LWO2* points = nullptr;
    auto const skip_chunk = [&](std::uint32_t chunk_size) {
        seek_or_throw(file, static_cast<std::uint32_t>(chunk_size + (chunk_size & 1)), SeekOrigin::current);
        return file.tell();
    };
    std::int64_t position = 0;
    do {
        auto const id = read_chunk_id(file);
        auto const chunk_size = read_chunk_id(file);
        switch (id) {
        case chunk_id("VMAP"):
            model_loader.log("VMAP Chunk found");
            if (points == nullptr) {
                model_loader.log("VMAP Chunk found but not expected");
                position = skip_chunk(chunk_size);
                points = nullptr;
            } else {
                position = read_vertex_map(file, object, points, chunk_size);
            }
            break;
        case chunk_id("LAYR"):
            model_loader.log("LAYR Chunk found");
            position = read_layer(file, object, &layer, static_cast<std::int32_t>(chunk_size));
            polygons = nullptr;
            points = nullptr;
            break;
        case chunk_id("POLS"):
            model_loader.log("POLS Chunk found");
            if (points == nullptr) {
                model_loader.log("POLS Chunk found but not expected!");
                position = skip_chunk(chunk_size);
                points = nullptr;
            } else {
                polygons = layer->add_polygon_list(points);
                position = read_polygons(file, polygons, static_cast<std::int32_t>(chunk_size));
            }
            break;
        case chunk_id("SURF"):
            model_loader.log("SURF Chunk found");
            position = read_surface(file, object, static_cast<std::int32_t>(chunk_size));
            break;
        case chunk_id("CLIP"):
            model_loader.log("CLIP Chunk found");
            position = read_clip(file, object, chunk_size);
            break;
        case chunk_id("PNTS"):
            model_loader.log("PNTS Chunk found");
            points = layer->add_point_list();
            position = read_points(file, points, static_cast<std::int32_t>(chunk_size));
            break;
        case chunk_id("TAGS"):
            model_loader.log("TAGS Chunk found");
            position = read_tags(file, tags, static_cast<std::int32_t>(chunk_size));
            break;
        case chunk_id("PTAG"):
            model_loader.log("PTAG Chunk found");
            if (polygons == nullptr) {
                model_loader.log("PTAG Chunk found but not expected!");
                position = skip_chunk(chunk_size);
                polygons = nullptr;
            } else {
                position = read_polygon_tags(file, object, polygons, tags, static_cast<std::int32_t>(chunk_size));
            }
            break;
        case chunk_id("VMAD"):
            model_loader.log("VMAD Chunk found");
            if (polygons == nullptr) {
                model_loader.log("VMAD Chunk found but not expected");
                position = skip_chunk(chunk_size);
                polygons = nullptr;
            } else {
                position = read_discontinuous_vertex_map(file, object, polygons, chunk_size);
            }
            break;
        default:
            position = skip_chunk(chunk_size);
            break;
        }
    } while (position - start < length);
}

ObjectReference LightwaveLoader::load(JobState* job_state, File& file) {
    ObjectReference result;
    if (model_loader.verbose) {
        model_loader.file_path.assign(file.path());
    }
    if (!file.open_for_reading()) {
        model_loader.log("Cannot open file");
        return result;
    }
    try {
        auto const header = read_chunk_id(file);
        if (header == FORM_ID) {
            auto const size = read_chunk_id(file);
            if (file.size() - FORM_HEADER_SIZE == std::int64_t{size}) {
                auto const type = read_chunk_id(file);
                if (type == chunk_id("LWO2")) {
                    model_loader.log("LWO2 File detected");
                    auto* object = new Object_LWO2();
                    result.reset(object);
                    read_chunks(file, object, static_cast<std::int32_t>(size - FORM_TYPE_SIZE));
                } else if (type == chunk_id("LWOB")) {
                    throw_file_read_exception(std::string("Old LWOB File detected. Loading not supported"));
                }
            }
        } else {
            model_loader.log("Wrong header: %x (%x)", header, FORM_ID);
        }
    } catch (LWFileReadException& exception) {
        result.reset();
        job_state->add_path_error_formatted(file.path(), "%s", exception.what());
    }
    file.close();
    return result;
}
}
