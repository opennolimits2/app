#pragma once

#include "engine/bitmap.hpp"
#include "engine/file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>

namespace engine {

struct LightMap : RefObject {
    explicit LightMap(File* file);

    IntrusivePointer<Bitmap> bitmap;

    void save(File* file) const;
};

}
