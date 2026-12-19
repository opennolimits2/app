#include "engine/dbo_conversion.hpp"

#include "engine/lightwave/lightwave_object_loader.hpp"

#include <string>

namespace engine {

void MeshConversionDBO::throw_import_exception(char const* message) {
    throw MeshConversionDBO::ImportException(std::string(message));
}

}
