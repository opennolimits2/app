#include "engine/occlusion_query.hpp"

#include "engine/renderer.hpp"

namespace engine {

OcclusionQuery::OcclusionQuery(QueryType type) : query_type(type) {
    register_renderer_object();
}

OcclusionQuery::~OcclusionQuery() {
    unregister_renderer_object();
}

}
