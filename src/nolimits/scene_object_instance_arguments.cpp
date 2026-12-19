#include "nolimits/scene_object_instance_arguments.hpp"

#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_memento.hpp"

namespace nolimits {
SceneObjectInstanceArguments::SceneObjectInstanceArguments(NLPickMemento const* memento) {
    if (memento == nullptr) {
        return;
    }
    auto const* const cast = dynamic_cast<SceneObjectMemento const*>(memento);
    if (cast == nullptr) {
        report_wrong_memento_class();
    }
    if (cast->pick_index == 0) {
        reserved_value = cast->reserved_value;
    }
}
}
