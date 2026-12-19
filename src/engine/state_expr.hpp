#pragma once

#include "engine/render_program_expression.hpp"
#include "engine/render_target_attachment_bit.hpp"

#include <array>
#include <string>

namespace engine::renderprogramparser {
struct StateExpr : InternObject {
    virtual void collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit& excluded) const = 0;
    virtual std::string name() const = 0;
};
}
