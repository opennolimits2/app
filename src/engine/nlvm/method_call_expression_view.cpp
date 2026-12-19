#include "engine/nlvm/method_call_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"

#include <array>
#include <string>

namespace engine::nlvm {
MethodCallExpressionView::MethodCallExpressionView(SourceLocation const& location, ExpressionView* target_value, ExpressionListView const* arguments_value)
    : ExpressionView(location), target(target_value), arguments(arguments_value) {
}

ExpressionView const* MethodCallExpressionView::as_method_call() const {
    return this;
}

bool MethodCallExpressionView::is_this() const {
    return target->is_this();
}

bool MethodCallExpressionView::is_super() const {
    return target->is_super();
}

bool MethodCallExpressionView::requires_this() const {
    if (target->requires_this()) {
        return true;
    }
    if (arguments == nullptr) {
        return false;
    }
    return any_requires_this(arguments->elements);
}

void MethodCallExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    if (!is_value || !checked) {
        compute_constant_value(compiler, constant);
        return;
    }
    target->compute_constant_value(compiler, constant);
}

bool MethodCallExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (checked && generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    auto pushed = target->generate_pre_method_call_code(compiler, assembler);
    if (arguments != nullptr) {
        for (auto const* const argument : arguments->elements) {
            if (argument->argument_flag && argument->value_type.type == TypeInfoType::descriptor &&
                same_name(argument->value_type.descriptor.get(), compiler->string_class_name)) {
                if (!argument->checked) {
                    compiler->add_warning(CompilerMessageCode::resource_argument_not_constant, nullptr, argument->location);
                } else {
                    ConstantValue constant;
                    argument->compute_constant_value(compiler, &constant);
                    auto const index = assembler->add_string_constant(location, constant.text);
                    if (index != 0) {
                        compiler->query_compiling_class()->add_string_constant_use(index);
                    } else {
                        pushed = false;
                    }
                }
            }
            pushed = argument->generate_push_value_code(compiler, assembler) & pushed;
        }
    }
    return target->generate_method_call_code(compiler, assembler) & pushed;
}
}
