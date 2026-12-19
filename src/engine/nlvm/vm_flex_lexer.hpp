#pragma once

#include "engine/flex_lexer.hpp"

namespace engine::nlvm {
struct NLVMFlexLexer : FlexLexer {
    using FlexLexer::FlexLexer;
};
}
