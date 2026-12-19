#include "nolimits/multi_browser.hpp"

namespace nolimits {

char const* bitmap_file_filter(bool portable_only) {
    if (portable_only) {
        return "All supported bitmap files|*.png;*.jpg|PNG Bitmap (*.png)|*.png|JPEG Bitmap (*.jpg)|*.jpg||";
    }
    return "All supported bitmap files|*.tga;*.png;*.jpg;*.bmp;*.dds;*.gif|Targa Bitmap (*.tga)|*.tga|PNG Bitmap (*.png)|*.png|JPEG Bitmap "
           "(*.jpg)|*.jpg|BMP Bitmap (*.bmp)|*.bmp|DDS Bitmap (*.dds)|*.dds|GIF Bitmap (*.gif)|*.gif||";
}

char const* terrain_water_file_filter() {
    return "NoLimits 2 Water Setup file (*.nl2TerrainWater)|*.nl2TerrainWater||";
}

char const* terrain_layer_file_filter() {
    return "NoLimits 2 Terrain Layer file (*.nl2TerrainLayer)|*.nl2TerrainLayer||";
}

char const* terrain_layers_file_filter() {
    return "NoLimits 2 Terrain Layers Setup file (*.nl2TerrainLayers)|*.nl2TerrainLayers||";
}

char const* environment_file_filter() {
    return "NoLimits 2 Environment file (*.nl2env)|*.nl2env||";
}

char const* script_file_filter() {
    return "NoLimits 2 Script Description file (*.nl2script)|*.nl2script||";
}

char const* video_file_filter() {
    return "Ogg Theora video file (*.ogv)|*.ogv||";
}

}
