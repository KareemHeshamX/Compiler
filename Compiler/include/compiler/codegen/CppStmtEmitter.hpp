#pragma once

#include <string>
#include <unordered_map>

#include "compiler/ast/AstNodes.hpp"
#include "compiler/codegen/CodeWriter.hpp"
#include "compiler/codegen/CppExprEmitter.hpp"

namespace compiler::codegen {

class CppStmtEmitter {
public:
    explicit CppStmtEmitter(CodeWriter& writer);
    void emitBlock(const ast::Block& block);
    void emitStatement(const ast::Stmt& stmt);
    std::string cppType(const std::string& gameType) const;
    std::string defaultValue(const std::string& gameType) const;
    std::string functionSignature(const ast::FunctionDecl& function) const;

private:
    CodeWriter& writer_;
    CppExprEmitter expr_;
    const std::unordered_map<std::string, std::string> typeMap_ {
        {"score", "int"},
        {"value", "double"},
        {"player", "string"},
        {"state", "bool"},
    };
    const std::unordered_map<std::string, std::string> defaults_ {
        {"score", "0"},
        {"value", "0.0"},
        {"player", "\"\""},
        {"state", "false"},
    };
};

}  // namespace compiler::codegen
