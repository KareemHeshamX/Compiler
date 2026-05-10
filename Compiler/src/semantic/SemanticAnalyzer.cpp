#include "compiler/semantic/SemanticAnalyzer.hpp"

#include <utility>

namespace compiler::semantic {

SemanticAnalyzer::SemanticAnalyzer(errors::ErrorReporter& errors) : errors_(errors) {}

void SemanticAnalyzer::pushScope() { scopes_.emplace_back(); }

void SemanticAnalyzer::popScope() {
    if (!scopes_.empty()) {
        scopes_.pop_back();
    }
}

void SemanticAnalyzer::declare(const std::string& name, const std::string& dtype) {
    if (scopes_.empty()) {
        pushScope();
    }
    scopes_.back()[name] = dtype;
}

std::string SemanticAnalyzer::lookup(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        const auto found = it->find(name);
        if (found != it->end()) {
            return found->second;
        }
    }
    return "";
}

bool SemanticAnalyzer::canAssign(const std::string& lhsType, const std::string& rhsType) const {
    if (lhsType == rhsType) return true;
    if (lhsType == "value" && rhsType == "score") return true;
    return false;
}

void SemanticAnalyzer::analyze(const ast::Program& program) {
    functions_.clear();
    for (const auto& fn : program.functions) {
        functions_[fn.name] = fn;
    }
    for (const auto& fn : program.functions) {
        visitFunction(fn);
    }
}

void SemanticAnalyzer::visitFunction(const ast::FunctionDecl& function) {
    currentReturnType_ = function.returnType.name;
    pushScope();
    for (const auto& param : function.params) {
        declare(param.name, param.type.name);
    }
    for (const auto& st : function.body.statements) {
        visitStatement(*st);
    }
    popScope();
}

void SemanticAnalyzer::visitStatement(const ast::Stmt& stmt) {
    if (const auto* p = dynamic_cast<const ast::DeclarationStmt*>(&stmt)) {
        declare(p->name, p->type.name);
        if (p->initializer != nullptr) {
            const auto rhs = visitExpr(*p->initializer);
            if (!canAssign(p->type.name, rhs)) {
                errors_.addError("semantic", "Type mismatch in declaration of '" + p->name + "'");
            }
        }
        return;
    }
    if (const auto* p = dynamic_cast<const ast::AssignmentStmt*>(&stmt)) {
        const auto lhs = visitExpr(*p->target);
        const auto rhs = visitExpr(*p->value);
        if (!canAssign(lhs, rhs)) {
            errors_.addError("semantic", "Type mismatch in assignment");
        }
        return;
    }
    if (const auto* p = dynamic_cast<const ast::IfStmt*>(&stmt)) {
        const auto cond = visitExpr(*p->condition);
        if (cond != "state") {
            errors_.addError("semantic", "Condition in check must be state");
        }
        pushScope();
        for (const auto& st : p->thenBlock.statements) visitStatement(*st);
        popScope();
        if (p->elseBlock) {
            pushScope();
            for (const auto& st : p->elseBlock->statements) visitStatement(*st);
            popScope();
        }
        return;
    }
    if (const auto* p = dynamic_cast<const ast::WhileStmt*>(&stmt)) {
        const auto cond = visitExpr(*p->condition);
        if (cond != "state") {
            errors_.addError("semantic", "Condition in loop must be state");
        }
        pushScope();
        for (const auto& st : p->body.statements) visitStatement(*st);
        popScope();
        return;
    }
    if (const auto* p = dynamic_cast<const ast::ForStmt*>(&stmt)) {
        pushScope();
        declare(p->init.name, p->init.kind == "decl" ? p->init.type.name : "score");
        visitExpr(*p->condition);
        for (const auto& st : p->body.statements) visitStatement(*st);
        popScope();
        return;
    }
    if (const auto* p = dynamic_cast<const ast::ReturnStmt*>(&stmt)) {
        const auto found = visitExpr(*p->value);
        if (!canAssign(currentReturnType_, found)) {
            errors_.addError("semantic", "Return type mismatch");
        }
        return;
    }
    if (const auto* p = dynamic_cast<const ast::IOStmt*>(&stmt)) {
        visitExpr(*p->argument);
        return;
    }
    if (const auto* p = dynamic_cast<const ast::ExprStmt*>(&stmt)) {
        visitExpr(*p->expr);
    }
}

std::string SemanticAnalyzer::visitExpr(const ast::Expr& expr) {
    if (const auto* p = dynamic_cast<const ast::IdentifierExpr*>(&expr)) {
        const auto t = lookup(p->name);
        if (t.empty()) {
            errors_.addError("semantic", "Undeclared identifier '" + p->name + "'");
            return "score";
        }
        return t;
    }
    if (dynamic_cast<const ast::NumberExpr*>(&expr) != nullptr) return "score";
    if (dynamic_cast<const ast::StringExpr*>(&expr) != nullptr) return "player";
    if (dynamic_cast<const ast::BoolExpr*>(&expr) != nullptr) return "state";
    if (const auto* p = dynamic_cast<const ast::UnaryExpr*>(&expr)) return visitExpr(*p->operand);
    if (const auto* p = dynamic_cast<const ast::BinaryExpr*>(&expr)) {
        const auto l = visitExpr(*p->left);
        const auto r = visitExpr(*p->right);
        if (p->op == "==" || p->op == "!=" || p->op == "<" || p->op == "<=" || p->op == ">" || p->op == ">=" || p->op == "&&" || p->op == "||") {
            return "state";
        }
        if (l == "value" || r == "value") return "value";
        return "score";
    }
    if (const auto* p = dynamic_cast<const ast::FunctionCallExpr*>(&expr)) {
        const auto it = functions_.find(p->callee);
        if (it == functions_.end()) {
            errors_.addError("semantic", "Call to undeclared function '" + p->callee + "'");
            return "score";
        }
        return it->second.returnType.name;
    }
    if (const auto* p = dynamic_cast<const ast::ArrayAccessExpr*>(&expr)) {
        return lookup(p->arrayName);
    }
    return "score";
}

}  // namespace compiler::semantic
