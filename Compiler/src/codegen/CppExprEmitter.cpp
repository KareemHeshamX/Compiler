#include "compiler/codegen/CppExprEmitter.hpp"

#include <stdexcept>

namespace compiler::codegen {

std::string CppExprEmitter::emitExpr(const ast::Expr& expr) const {
    if (const auto* p = dynamic_cast<const ast::IdentifierExpr*>(&expr)) return p->name;
    if (const auto* p = dynamic_cast<const ast::NumberExpr*>(&expr)) return p->value;
    if (const auto* p = dynamic_cast<const ast::StringExpr*>(&expr)) return p->value;
    if (const auto* p = dynamic_cast<const ast::BoolExpr*>(&expr)) return p->value ? "true" : "false";
    if (const auto* p = dynamic_cast<const ast::UnaryExpr*>(&expr)) return "(" + p->op + emitExpr(*p->operand) + ")";
    if (const auto* p = dynamic_cast<const ast::BinaryExpr*>(&expr)) return "(" + emitExpr(*p->left) + " " + p->op + " " + emitExpr(*p->right) + ")";
    if (const auto* p = dynamic_cast<const ast::FunctionCallExpr*>(&expr)) {
        std::string args;
        for (std::size_t i = 0; i < p->arguments.size(); ++i) {
            args += emitExpr(*p->arguments[i]);
            if (i + 1 < p->arguments.size()) args += ", ";
        }
        return p->callee + "(" + args + ")";
    }
    if (const auto* p = dynamic_cast<const ast::ArrayAccessExpr*>(&expr)) return p->arrayName + "[" + emitExpr(*p->index) + "]";
    throw std::runtime_error("Unsupported expression for C++ emission");
}

std::string CppExprEmitter::emitLValue(const ast::Expr& expr) const {
    if (const auto* p = dynamic_cast<const ast::IdentifierExpr*>(&expr)) return p->name;
    if (const auto* p = dynamic_cast<const ast::ArrayAccessExpr*>(&expr)) return p->arrayName + "[" + emitExpr(*p->index) + "]";
    throw std::runtime_error("Unsupported lvalue");
}

}  // namespace compiler::codegen
