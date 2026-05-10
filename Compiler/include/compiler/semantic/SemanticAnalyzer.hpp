#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "compiler/ast/AstNodes.hpp"
#include "compiler/errors/ErrorReporter.hpp"

namespace compiler::semantic {

class SemanticAnalyzer {
public:
    explicit SemanticAnalyzer(errors::ErrorReporter& errors);
    void analyze(const ast::Program& program);

private:
    errors::ErrorReporter& errors_;
    std::unordered_map<std::string, ast::FunctionDecl> functions_;
    std::vector<std::unordered_map<std::string, std::string>> scopes_;
    std::string currentReturnType_;

    void pushScope();
    void popScope();
    void declare(const std::string& name, const std::string& dtype);
    std::string lookup(const std::string& name) const;
    void visitFunction(const ast::FunctionDecl& function);
    void visitStatement(const ast::Stmt& stmt);
    std::string visitExpr(const ast::Expr& expr);
    bool canAssign(const std::string& lhsType, const std::string& rhsType) const;
};

}  // namespace compiler::semantic
