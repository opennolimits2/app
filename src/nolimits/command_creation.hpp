#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"

namespace nolimits {

template <typename Command>
engine::IntrusivePointer<NLCommand> named_command(Command* created, char const* name) {
    created->set_name(name);
    return engine::IntrusivePointer<NLCommand>{created};
}

}
