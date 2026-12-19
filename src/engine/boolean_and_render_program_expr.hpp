#pragma once

#include "engine/render_target_attachment_bit.hpp"
#include "engine/state_expr.hpp"

#include <array>
#include <string>

namespace engine {
struct BooleanAndRenderProgramExpr : renderprogramparser::StateExpr {
    renderprogramparser::StateExpr const* left = nullptr;
    renderprogramparser::StateExpr const* right = nullptr;

    BooleanAndRenderProgramExpr(renderprogramparser::StateExpr const* left, renderprogramparser::StateExpr const* right)
        : left(left), right(right) {
    }

    void collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit& excluded) const override;
    std::string name() const override;
};
}
