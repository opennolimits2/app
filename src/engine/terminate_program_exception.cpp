#include "engine/terminate_program_exception.hpp"

#include <string>

namespace engine {

TerminateProgramException::TerminateProgramException(std::string const& message) : RuntimeException(message, false) {}

}
