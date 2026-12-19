#include "engine/transparent_queue.hpp"

#include "engine/entity_parameters.hpp"
#include "engine/vertex_input_layout.hpp"

namespace engine {
VertexInputLayout* TransparentQueueItem::item_layout() const {
    return const_cast<VertexInputLayout*>(indexed_source.layout);
}

EntityParameters* TransparentQueueItem::item_parameters() const {
    return parameters;
}

void* TransparentQueueItem::item_render_state() const {
    return render_state;
}
}
