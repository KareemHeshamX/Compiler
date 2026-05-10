#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace compiler::ast {

struct ImportStmt {
    std::string target;
};

struct TypeNode {
    std::string name;
};

struct Param {
    TypeNode type;
    std::string name;
};

struct Expr {
    virtual ~Expr() = default;
};

struct IdentifierExpr final : Expr {
    std::string name;
};

struct NumberExpr final : Expr {
    std::string value;
};

struct StringExpr final : Expr {
    std::string value;
};

struct BoolExpr final : Expr {
    bool value {false};
};

struct UnaryExpr final : Expr {
    std::string op;
    std::unique_ptr<Expr> operand;
};

struct BinaryExpr final : Expr {
    std::unique_ptr<Expr> left;
    std::string op;
    std::unique_ptr<Expr> right;
};

struct FunctionCallExpr final : Expr {
    std::string callee;
    std::vector<std::unique_ptr<Expr>> arguments;
};

struct ArrayAccessExpr final : Expr {
    std::string arrayName;
    std::unique_ptr<Expr> index;
};

struct Stmt {
    virtual ~Stmt() = default;
};

struct Block {
    std::vector<std::unique_ptr<Stmt>> statements;
};

struct DeclarationStmt final : Stmt {
    TypeNode type;
    std::string name;
    std::unique_ptr<Expr> initializer;
    std::unique_ptr<NumberExpr> arraySize;
};

struct AssignmentStmt final : Stmt {
    std::unique_ptr<Expr> target;
    std::unique_ptr<Expr> value;
};

struct IfStmt final : Stmt {
    std::unique_ptr<Expr> condition;
    Block thenBlock;
    std::unique_ptr<Block> elseBlock;
};

struct WhileStmt final : Stmt {
    std::unique_ptr<Expr> condition;
    Block body;
};

struct ForInit {
    std::string kind;
    TypeNode type;
    std::string name;
    std::unique_ptr<Expr> value;
};

struct ForUpdate {
    std::string kind;
    std::string name;
    std::unique_ptr<Expr> value;
    std::string op;
};

struct ForStmt final : Stmt {
    ForInit init;
    std::unique_ptr<Expr> condition;
    ForUpdate update;
    Block body;
};

struct ReturnStmt final : Stmt {
    std::unique_ptr<Expr> value;
};

struct IOStmt final : Stmt {
    std::string op;
    std::unique_ptr<Expr> argument;
};

struct ExprStmt final : Stmt {
    std::unique_ptr<Expr> expr;
};

struct FunctionDecl {
    TypeNode returnType;
    std::string name;
    std::vector<Param> params;
    Block body;
};

struct Program {
    std::vector<ImportStmt> imports;
    std::vector<FunctionDecl> functions;
};

}  // namespace compiler::ast
