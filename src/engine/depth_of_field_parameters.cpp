#include "engine/depth_of_field_parameters.hpp"

namespace engine {

DepthOfFieldParameters& DepthOfFieldParameters::instance() {
    static DepthOfFieldParameters parameters;
    return parameters;
}

}
