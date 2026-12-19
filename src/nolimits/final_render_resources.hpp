#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/ref_object.hpp"
#include "engine/renderer.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/final_render.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/rail_profile_sweep.hpp"
#include "nolimits/track_lod_materials.hpp"
#include "nolimits/track_sky_light.hpp"

#include <cstdint>

namespace nolimits {

struct Track;

engine::FilePath nolimits2_resource_path();

engine::IntrusivePointer<engine::RefObject> find_material(void* material_cache, void* material_loader, engine::FilePath const& path);

void apply_box_texture_mapping(engine::MeshBase* mesh, TextureMappingOptions const& options);
void apply_box_texture_mapping_to_material(engine::MeshBase* mesh, engine::RefObject* material, TextureMappingOptions const& options);
void apply_box_texture_mapping(engine::Model* model, TextureMappingOptions const& options);

}
