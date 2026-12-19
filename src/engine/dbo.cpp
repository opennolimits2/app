#include "engine/dbo_format.hpp"

#include "engine/dbo_conversion.hpp"
#include "engine/file_decode_exception.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/log_function.hpp"

#include <algorithm>
#include <string>

namespace engine {
IntrusivePointer<Model> dboformat::Dbo::convert(JobState*, FilePath const* directory, DboModelOptions const* options) {
    IntrusivePointer<Model> result;
    auto* const root_frame = root.get();
    if (root_frame == nullptr) {
        return result;
    }
    result = create_model();
    result->source_path.assign(*directory);
    if (root_frame->mesh == nullptr) {
        return result;
    }
    try {
        root_frame->convert(result.get(), options);
    } catch (MeshConversionDBO::ImportException& exception) {
        log_leveled(LogLevel::error, "%s\n", exception.what());
        result.reset();
    }
    return result;
}
}
