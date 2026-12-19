#include "engine/loader.hpp"

#include "engine/dbo_format.hpp"
#include "engine/file_decode_exception.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/log_function.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace engine::dboformat {
namespace {
constexpr std::size_t MAGIC_SIZE = 8;
}

void Loader::throw_exception(char const* message) {
    throw Loader::dboexception(std::string(message));
}

void Loader::read_text(File* file, std::string* text) const {
    auto const length = read_dword(file);
    auto zero_seen = false;
    for (std::uint32_t index = 0; index != length; ++index) {
        auto const value = file->read_byte();
        if (value < 0) {
            throw_exception("cannot read byte");
        }
        zero_seen = zero_seen || (value & 0xff) == 0;
        if (!zero_seen) {
            text->push_back(static_cast<char>(value));
        }
    }
}

std::uint32_t Loader::read_dword(File* file) const {
    std::uint32_t value = 0;
    if (!file->read_uint32(value)) {
        throw_exception("cannot read dword");
    }
    return value;
}

std::uint32_t Loader::read_byte(File* file) const {
    auto const value = file->read_byte();
    if (value < 0) {
        throw_exception("cannot read byte");
    }
    return static_cast<std::uint32_t>(value) & 0xff;
}

float Loader::read_float(File* file) const {
    float value = 0;
    if (!file->read_float(value)) {
        throw_exception("cannot read float");
    }
    return value;
}

void Loader::skip_bytes(File* file, std::uint32_t size) const {
    if (!file->seek(static_cast<std::int64_t>(size), SeekOrigin::current)) {
        throw_exception("cannot skip bytes");
    }
}

void Loader::read_bytes(File* file, void* buffer, std::uint32_t size) const {
    if (size == UINT32_MAX) {
        throw_exception("invalid count");
    }
    if (file->read(buffer, size, 1) != 1) {
        throw_exception("cannot read bytes");
    }
}

void Loader::read_transformation(File* file, std::array<float, 16>* transformation) const {
    for (std::size_t index = 0; index != transformation->size(); ++index) {
        (*transformation)[index] = read_float(file);
    }
}

void Loader::read_bounds(File* file, std::array<float, 17>* bounds) const {
    for (std::size_t index = 0; index != bounds->size(); ++index) {
        (*bounds)[index] = read_float(file);
    }
}

void Loader::read_frame(File* file, std::unique_ptr<Frame>* destination) const {
    auto id = read_dword(file);
    auto size = read_dword(file);
    if (id != 0) {
        destination->reset(new Frame);
    }
    for (;; id = read_dword(file), size = read_dword(file)) {
        switch (static_cast<FrameBlock>(id)) {
        case FrameBlock::end:
            return;
        case FrameBlock::name: {
            auto* const frame = destination->get();
            frame->name.clear();
            read_text(file, &frame->name);
            log_verbose("Name: %s\n", destination->get()->name.c_str());
            break;
        }
        case FrameBlock::transformation:
            read_transformation(file, &destination->get()->transformation);
            break;
        case FrameBlock::mesh:
            read_mesh(file, &destination->get()->mesh);
            break;
        case FrameBlock::first_child: {
            read_frame(file, &destination->get()->first_child);
            auto* const child = destination->get()->first_child.get();
            if (child != nullptr) {
                child->parent = destination->get();
            }
            break;
        }
        case FrameBlock::next_sibling:
            read_frame(file, &destination->get()->next_sibling);
            break;
        case FrameBlock::position: {
            auto* const frame = destination->get();
            frame->position.x = read_float(file);
            frame->position.y = read_float(file);
            frame->position.z = read_float(file);
            break;
        }
        case FrameBlock::rotation: {
            auto* const frame = destination->get();
            frame->rotation.x = read_float(file);
            frame->rotation.y = read_float(file);
            frame->rotation.z = read_float(file);
            break;
        }
        case FrameBlock::scale: {
            auto* const frame = destination->get();
            frame->scale.x = read_float(file);
            frame->scale.y = read_float(file);
            frame->scale.z = read_float(file);
            break;
        }
        default:
            log_verbose("InFrame: %d %d\n", id, size);
            skip_bytes(file, size);
            break;
        }
    }
}

void Loader::read_mesh(File* file, std::unique_ptr<Mesh>* destination) const {
    auto id = read_dword(file);
    auto size = read_dword(file);
    if (id != 0) {
        destination->reset(new Mesh);
    }
    for (;; id = read_dword(file), size = read_dword(file)) {
        switch (static_cast<MeshBlock>(id)) {
        case MeshBlock::end:
            return;
        case MeshBlock::fvf: {
            auto const value = read_dword(file);
            destination->get()->fvf = value;
            log_verbose("FVF: %d\n", value);
            break;
        }
        case MeshBlock::fvf_size: {
            auto const value = read_dword(file);
            destination->get()->fvf_size = value;
            log_verbose("FVFSize: %d\n", value);
            break;
        }
        case MeshBlock::vertex_count: {
            auto const value = read_dword(file);
            destination->get()->vertex_count = value;
            log_verbose("VertexCount: %d\n", value);
            break;
        }
        case MeshBlock::index_count: {
            auto const value = read_dword(file);
            destination->get()->index_count = value;
            log_verbose("IndexCount: %d\n", value);
            break;
        }
        case MeshBlock::vertex_data: {
            auto* const mesh = destination->get();
            if (size != mesh->fvf_size * mesh->vertex_count) {
                throw_exception("invalid vertex data");
            }
            mesh->vertex_data.resize(size);
            read_bytes(file, destination->get()->vertex_data.data(), size);
            break;
        }
        case MeshBlock::index_data: {
            auto* const mesh = destination->get();
            auto const count = mesh->index_count;
            if (size != count << 1) {
                throw_exception("invalid index data");
            }
            mesh->index_data.resize(count);
            for (std::uint64_t index = 0; index != count; ++index) {
                std::uint16_t value = 0;
                if (!file->read_uint16(value)) {
                    throw_exception("cannot read ushort");
                }
                destination->get()->index_data[index] = value;
            }
            break;
        }
        case MeshBlock::primitive_type:
            destination->get()->primitive_type = read_dword(file);
            break;
        case MeshBlock::draw_vertex_count:
            destination->get()->draw_vertex_count = read_dword(file);
            break;
        case MeshBlock::draw_primitive_count:
            destination->get()->draw_primitive_count = read_dword(file);
            break;
        case MeshBlock::bone_count:
            destination->get()->bone_count = read_dword(file);
            break;
        case MeshBlock::silent_skip:
            skip_bytes(file, size);
            break;
        case MeshBlock::default_material: {
            auto const value = read_byte(file) != 0;
            destination->get()->default_material = value;
            break;
        }
        case MeshBlock::multi_material_count:
            destination->get()->multi_material_count = read_dword(file);
            break;
        case MeshBlock::use_material: {
            auto const value = read_byte(file) != 0;
            destination->get()->use_material = value;
            break;
        }
        case MeshBlock::bounds:
            read_bounds(file, &destination->get()->bounds);
            break;
        case MeshBlock::texture_count:
            destination->get()->texture_count = read_dword(file);
            break;
        case MeshBlock::textures: {
            auto* const mesh = destination->get();
            read_textures(file, mesh->texture_count, &mesh->textures);
            break;
        }
        case MeshBlock::wireframe: {
            auto const value = read_byte(file) != 0;
            destination->get()->wireframe = value;
            break;
        }
        case MeshBlock::light: {
            auto const value = read_byte(file) != 0;
            destination->get()->light = value;
            break;
        }
        case MeshBlock::cull: {
            auto const value = read_byte(file) != 0;
            destination->get()->cull = value;
            log_verbose("Cull: %d\n", value);
            break;
        }
        case MeshBlock::ignored_132:
        case MeshBlock::ignored_133:
        case MeshBlock::ignored_137:
        case MeshBlock::ignored_159:
        case MeshBlock::ignored_160:
            read_byte(file);
            break;
        case MeshBlock::transparency: {
            auto const value = read_byte(file) != 0;
            destination->get()->transparency = value;
            log_verbose("Transpacency: %d\n", value);
            break;
        }
        case MeshBlock::ghost: {
            auto const value = read_byte(file) != 0;
            destination->get()->ghost = value;
            log_verbose("Ghost: %d\n", value);
            break;
        }
        case MeshBlock::ghost_mode: {
            auto const value = read_dword(file);
            destination->get()->ghost_mode = value;
            log_verbose("GhostMode: %d\n", value);
            break;
        }
        case MeshBlock::sub_frames: {
            auto const count = read_dword(file);
            if (count == UINT32_MAX) {
                throw_exception("invalid sub frame count");
            }
            destination->get()->sub_frames.resize(count);
            for (std::uint64_t index = 0; index != count; ++index) {
                read_frame(file, &destination->get()->sub_frames[index]);
            }
            break;
        }
        case MeshBlock::multi_materials: {
            auto* const mesh = destination->get();
            read_multi_materials(file, mesh->multi_material_count, &mesh->multi_materials);
            break;
        }
        case MeshBlock::visible: {
            auto const value = read_byte(file) != 0;
            destination->get()->visible = value;
            log_verbose("Visible: %d\n", value);
            break;
        }
        case MeshBlock::arbitrary_value:
            destination->get()->arbitrary_value = read_dword(file);
            break;
        case MeshBlock::z_bias_flag: {
            auto const value = read_byte(file) != 0;
            destination->get()->z_bias_flag = value;
            break;
        }
        case MeshBlock::z_bias_slope:
            destination->get()->z_bias_slope = read_float(file);
            break;
        case MeshBlock::z_bias_depth:
            destination->get()->z_bias_depth = read_float(file);
            break;
        case MeshBlock::alpha_test_value: {
            auto const value = read_dword(file);
            destination->get()->alpha_test_value = value;
            log_verbose("AlphaTestValue: %d\n", value);
            break;
        }
        default:
            log_verbose("InMesh: %d %d\n", id, size);
            skip_bytes(file, size);
            break;
        }
    }
}

void Loader::read_textures(File* file, std::uint32_t count, std::vector<Texture>* textures) const {
    auto id = read_dword(file);
    auto size = read_dword(file);
    if (id != 0) {
        textures->resize(count);
    }
    if (count == 0) {
        return;
    }
    for (std::uint64_t index = 0;;) {
        auto* const texture = textures->data() + index;
        while (id != 0) {
            switch (static_cast<TextureBlock>(id)) {
            case TextureBlock::name:
                texture->name.clear();
                read_text(file, &texture->name);
                log_verbose("TexName: %s\n", texture->name.c_str());
                break;
            case TextureBlock::stage:
                texture->stage = read_dword(file);
                log_verbose("TexStage: %d\n", texture->stage);
                break;
            case TextureBlock::blend_mode:
                texture->blend_mode = read_dword(file);
                log_verbose("TexBlendMode: %d\n", texture->blend_mode);
                break;
            case TextureBlock::blend_argument_first:
                texture->blend_argument_first = read_dword(file);
                log_verbose("TexBlendArg1: %d\n", texture->blend_argument_first);
                break;
            case TextureBlock::blend_argument_second:
                texture->blend_argument_second = read_dword(file);
                log_verbose("TexBlendArg2: %d\n", texture->blend_argument_second);
                break;
            case TextureBlock::address_u:
                texture->address_u = read_dword(file);
                log_verbose("TexAddrU: %d\n", texture->address_u);
                break;
            case TextureBlock::address_v:
                texture->address_v = read_dword(file);
                log_verbose("TexAddrV: %d\n", texture->address_v);
                break;
            case TextureBlock::ignored_148:
            case TextureBlock::ignored_149:
            case TextureBlock::ignored_150:
            case TextureBlock::ignored_151:
            case TextureBlock::ignored_152:
            case TextureBlock::ignored_153:
                read_dword(file);
                break;
            default:
                log_notice("InTexture: %d %d\n", id, size);
                skip_bytes(file, size);
                break;
            }
            id = read_dword(file);
            size = read_dword(file);
        }
        id = read_dword(file);
        size = read_dword(file);
        if (++index == count) {
            return;
        }
    }
}

void Loader::read_multi_materials(File* file, std::uint32_t count, std::vector<MultiMaterial>* multi_materials) const {
    auto id = read_dword(file);
    auto size = read_dword(file);
    if (id != 0) {
        multi_materials->resize(count);
    }
    if (count == 0) {
        return;
    }
    for (std::uint32_t index = 0;;) {
        if (id == 0) {
            id = read_dword(file);
            size = read_dword(file);
            if (++index == count) {
                return;
            }
            continue;
        }
        log_notice("InMultiMat: %d %d\n", id, size);
        skip_bytes(file, size);
        id = read_dword(file);
        size = read_dword(file);
    }
}

DboReference Loader::read(ModelLoader* loader, JobState*, File* file) const {
    DboReference result;
    if (file == nullptr) {
        return result;
    }
    loader->file_path.assign(file->path());
    if (!file->open_for_reading()) {
        log_error("Cannot open file\n");
        return result;
    }
    std::string magic;
    auto failed = false;
    try {
        read_text(file, &magic);
        if (magic.size() != MAGIC_SIZE || std::memcmp(magic.data(), "MAGICDBO", MAGIC_SIZE) != 0) {
            throw_exception("Not a DBO file");
        }
        auto const major = read_dword(file);
        auto const minor = read_dword(file);
        auto const patch = read_dword(file);
        log_verbose("Version: %d %d %d\n", major, minor, patch);
        auto const block = read_dword(file);
        auto const block_size = read_dword(file);
        log_verbose("First block: %d %d\n", block, block_size);
        if (block == 1) {
            auto* const dbo = new Dbo;
            result.reset(dbo);
            read_frame(file, &dbo->root);
        }
    } catch (Loader::dboexception& exception) {
        log_error("%s\n", exception.what());
        failed = true;
    }
    file->close();
    if (failed) {
        result.reset();
    }
    return result;
}
}
