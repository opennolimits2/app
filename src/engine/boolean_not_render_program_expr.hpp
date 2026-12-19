#pragma once

#include "engine/render_target_attachment_bit.hpp"
#include "engine/state_expr.hpp"

#include <array>
#include <string>

namespace engine {
struct BooleanNotRenderProgramExpr : renderprogramparser::StateExpr {
    renderprogramparser::StateExpr const* operand = nullptr;

    explicit BooleanNotRenderProgramExpr(renderprogramparser::StateExpr const* operand) : operand(operand) {
    }

    void collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit& excluded) const override;
    std::string name() const override;
};
}
