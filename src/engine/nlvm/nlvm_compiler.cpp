#include "engine/nlvm/nlvm_compiler.hpp"

#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {

namespace {

template <typename Entry, typename EntryType>
std::string signature_text(TypeInfo const* owner, Symbol* name, Entry* const* first, Entry* const* last, bool listed, EntryType entry_type) {
    std::string text;
    if (owner != nullptr) {
        text = owner->to_string(true);
        text.push_back(' ');
    }
    text.append(name->name);
    text.push_back('(');
    if (listed) {
        auto const count = static_cast<std::uint32_t>(last - first);
        if (static_cast<std::int32_t>(count) >= 1) {
            text.append(entry_type(first[0])->to_string(true));
            if (count != 1) {
                for (std::uint64_t index = 1; index != count; ++index) {
                    text.push_back(',');
                    text.append(entry_type(first[index])->to_string(true));
                }
            }
        }
    }
    text.push_back(')');
    return text;
}

}

std::string call_signature_text(TypeInfo const* owner, Symbol* name, ExpressionListView const* arguments) {
    return signature_text(owner, name, arguments != nullptr ? arguments->elements.data() : nullptr,
                          arguments != nullptr ? arguments->elements.data() + arguments->elements.size() : nullptr, arguments != nullptr,[](ExpressionView const* argument) { return &argument->value_type; });
}

std::string method_signature_text(TypeInfo const* owner, Symbol* name, FormalParameterList const* parameters) {
    return signature_text(owner, name, parameters != nullptr ? parameters->parameters.data() : nullptr,
                          parameters != nullptr ? parameters->parameters.data() + parameters->parameters.size() : nullptr, parameters != nullptr,
                          [](ASTObject const* parameter) { return &static_cast<FormalParameterDeclaration const*>(parameter)->type_info; });
}

}
