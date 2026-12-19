#pragma once

#include "engine/model.hpp"

namespace nolimits {

void merge_nodes_sharing_parent(engine::Model* model, bool require_static, char const* name_prefix, char const* const* excluded_prefixes);
void flatten_model_nodes(engine::Model* model);

}
