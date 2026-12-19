#include "engine/ogg_av_stream.hpp"

#include "engine/aligned_memory.hpp"

namespace engine {
void VideoPlane::clear() {
    if (data == nullptr) {
        return;
    }
    free_aligned_elements(data);
    *this = {};
}
}
