#pragma once

#include <string>

#include "compiler/ast/AstNodes.hpp"

namespace compiler::codegen {

class CppExprEmitter {
public:
    std::string emitExpr(const ast::Expr& expr) const;
    std::string emitLValue(const ast::Expr& expr) const;
};

}  // namespace compiler::codegen
