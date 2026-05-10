#pragma once

#include <vector>

#include "compiler/ast/AstNodes.hpp"
#include "compiler/errors/ErrorReporter.hpp"
#include "compiler/lexer/Token.hpp"

namespace compiler::parser {

class Parser {
public:
    Parser(std::vector<lexer::Token> tokens, errors::ErrorReporter& errors);
    std::unique_ptr<ast::Program> parseProgram();

private:
    std::vector<lexer::Token> tokens_;
    errors::ErrorReporter& errors_;
    std::size_t pos_ {0};

    const lexer::Token& peek() const;
    const lexer::Token& peekNext() const;
    lexer::Token advance();
    bool check(lexer::TokenType type, const char* value = nullptr) const;
    bool match(lexer::TokenType type, const char* value = nullptr);
    lexer::Token expect(lexer::TokenType type, const char* value, const char* message);
    void addError(const std::string& message, const lexer::Token& token);

    ast::FunctionDecl parseFunction();
    std::vector<ast::Param> parseParams();
    ast::Param parseParam();
    ast::TypeNode parseType();
    ast::Block parseBlock();
    std::unique_ptr<ast::Stmt> parseStatement();
    std::unique_ptr<ast::Stmt> parseDeclaration();
    std::unique_ptr<ast::Stmt> parseAssignment();
    std::unique_ptr<ast::Stmt> parseIfStmt();
    std::unique_ptr<ast::Stmt> parseWhileStmt();
    std::unique_ptr<ast::Stmt> parseForStmt();
    std::unique_ptr<ast::Stmt> parseReturnStmt();
    std::unique_ptr<ast::Stmt> parseIoStmt();
    std::unique_ptr<ast::Expr> parseExpression();
    std::unique_ptr<ast::Expr> parseLogicalOr();
    std::unique_ptr<ast::Expr> parseLogicalAnd();
    std::unique_ptr<ast::Expr> parseEquality();
    std::unique_ptr<ast::Expr> parseComparison();
    std::unique_ptr<ast::Expr> parseTerm();
    std::unique_ptr<ast::Expr> parseFactor();
    std::unique_ptr<ast::Expr> parseUnary();
    std::unique_ptr<ast::Expr> parsePrimary();
    std::unique_ptr<ast::Expr> parseIdentifierUsage();
    std::unique_ptr<ast::FunctionCallExpr> parseFunctionCall(const std::string& callee);
};

}  // namespace compiler::parser
