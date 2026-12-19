#include "nolimits/paths.hpp"

#include "engine/file_path.hpp"
#include "nolimits/material_cache.hpp"
#include "nolimits/path_shader_key.hpp"

#include <cstdint>
#include <memory>
#include <string_view>

namespace nolimits {
PathTableEntry& PathTable::append_empty_entry() {
    return entries.emplace_back();
}

namespace {
constexpr std::uint32_t named_material_flag = 0x40000;
}

engine::IntrusivePointer<engine::RefObject> PathTable::cached_named_material(char const* name, std::uint16_t const* flags) {
    for (auto* entry = entries.data(); entry != entries.data() + entries.size(); ++entry) {
        auto const* const key = entry->named_flags_key.get();
        if (key == nullptr) {
            continue;
        }
        auto const& material = static_cast<engine::Material const&>(*entry->material);
        if (std::string_view(material.name) != std::string_view(name)) {
            continue;
        }
        if (*key != *flags) {
            continue;
        }
        return entry->material;
    }
    auto& entry = append_empty_entry();
    entry.named_flags_key = std::make_unique<std::uint16_t>(*flags);
    auto* const created = new engine::Material();
    entry.material.reset(created);
    created->set_name_text(name);
    created->flags |= named_material_flag;
    created->shrink_to_fit();
    return entry.material;
}

std::shared_ptr<engine::Shader> PathTable::find_shader(engine::RefObject* material, engine::ShaderFlag const& flags) const {
    auto const found = shaders.find(PathShaderKey(material, flags));
    if (found == shaders.end()) {
        return {};
    }
    return found->second;
}

void PathTable::insert_shader(engine::RefObject* material, engine::ShaderFlag const& flags, std::shared_ptr<engine::Shader> shader) {
    shaders.try_emplace(PathShaderKey(material, flags)).first->second = shader;
}
}
