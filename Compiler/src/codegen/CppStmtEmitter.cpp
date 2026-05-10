#include "compiler/codegen/CppStmtEmitter.hpp"

#include <stdexcept>

namespace compiler::codegen {

CppStmtEmitter::CppStmtEmitter(CodeWriter& writer) : writer_(writer) {}

std::string CppStmtEmitter::cppType(const std::string& gameType) const {
    const auto it = typeMap_.find(gameType);
    return it == typeMap_.end() ? "int" : it->second;
}

std::string CppStmtEmitter::defaultValue(const std::string& gameType) const {
    const auto it = defaults_.find(gameType);
    return it == defaults_.end() ? "0" : it->second;
}

std::string CppStmtEmitter::functionSignature(const ast::FunctionDecl& function) const {
    std::string params;
    for (std::size_t i = 0; i < function.params.size(); ++i) {
        params += cppType(function.params[i].type.name) + " " + function.params[i].name;
        if (i + 1 < function.params.size()) params += ", ";
    }
    return cppType(function.returnType.name) + " " + function.name + "(" + params + ")";
}

void CppStmtEmitter::emitBlock(const ast::Block& block) {
    if (block.statements.empty()) {
        writer_.emit(";");
        return;
    }
    for (const auto& st : block.statements) emitStatement(*st);
}

void CppStmtEmitter::emitStatement(const ast::Stmt& stmt) {
    if (const auto* p = dynamic_cast<const ast::DeclarationStmt*>(&stmt)) {
        if (p->arraySize) {
            writer_.emit("vector<" + cppType(p->type.name) + "> " + p->name + "(static_cast<size_t>(" + p->arraySize->value + "));");
            return;
        }
        if (p->initializer) {
            writer_.emit(cppType(p->type.name) + " " + p->name + " = " + expr_.emitExpr(*p->initializer) + ";");
        } else {
            writer_.emit(cppType(p->type.name) + " " + p->name + " = " + defaultValue(p->type.name) + ";");
        }
        return;
    }
    if (const auto* p = dynamic_cast<const ast::AssignmentStmt*>(&stmt)) {
        writer_.emit(expr_.emitLValue(*p->target) + " = " + expr_.emitExpr(*p->value) + ";");
        return;
    }
    if (const auto* p = dynamic_cast<const ast::IfStmt*>(&stmt)) {
        writer_.emit("if (" + expr_.emitExpr(*p->condition) + ") {");
        writer_.indent();
        emitBlock(p->thenBlock);
        writer_.dedent();
        writer_.emit("}");
        if (p->elseBlock) {
            writer_.emit("else {");
            writer_.indent();
            emitBlock(*p->elseBlock);
            writer_.dedent();
            writer_.emit("}");
        }
        return;
    }
    if (const auto* p = dynamic_cast<const ast::WhileStmt*>(&stmt)) {
        writer_.emit("while (" + expr_.emitExpr(*p->condition) + ") {");
        writer_.indent();
        emitBlock(p->body);
        writer_.dedent();
        writer_.emit("}");
        return;
    }
    if (const auto* p = dynamic_cast<const ast::ForStmt*>(&stmt)) {
        std::string init;
        if (p->init.kind == "decl") {
            init = cppType(p->init.type.name) + " " + p->init.name + " = " + expr_.emitExpr(*p->init.value);
        } else {
            init = p->init.name + " = " + expr_.emitExpr(*p->init.value);
        }
        std::string update;
        if (p->update.kind == "incdec") {
            update = p->update.name + p->update.op;
        } else {
            update = p->update.name + " = " + expr_.emitExpr(*p->update.value);
        }
        writer_.emit("for (" + init + "; " + expr_.emitExpr(*p->condition) + "; " + update + ") {");
        writer_.indent();
        emitBlock(p->body);
        writer_.dedent();
        writer_.emit("}");
        return;
    }
    if (const auto* p = dynamic_cast<const ast::ReturnStmt*>(&stmt)) {
        writer_.emit("return " + expr_.emitExpr(*p->value) + ";");
        return;
    }
    if (const auto* p = dynamic_cast<const ast::IOStmt*>(&stmt)) {
        if (p->op == "display") {
            writer_.emit("cout << " + expr_.emitExpr(*p->argument) + " << endl;");
        } else {
            writer_.emit("cin >> " + expr_.emitExpr(*p->argument) + ";");
        }
        return;
    }
    if (const auto* p = dynamic_cast<const ast::ExprStmt*>(&stmt)) {
        writer_.emit(expr_.emitExpr(*p->expr) + ";");
        return;
    }
    throw std::runtime_error("Unsupported statement");
}

}  // namespace compiler::codegen
