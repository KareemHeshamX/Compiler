#include "compiler/parser/Parser.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

namespace compiler::parser {

using lexer::Token;
using lexer::TokenType;

namespace {
std::unique_ptr<ast::Expr> cloneExpr(const ast::Expr& expr) {
    if (const auto* p = dynamic_cast<const ast::IdentifierExpr*>(&expr)) {
        auto x = std::make_unique<ast::IdentifierExpr>();
        x->name = p->name;
        return x;
    }
    if (const auto* p = dynamic_cast<const ast::ArrayAccessExpr*>(&expr)) {
        auto x = std::make_unique<ast::ArrayAccessExpr>();
        x->arrayName = p->arrayName;
        x->index = cloneExpr(*p->index);
        return x;
    }
    return nullptr;
}
}  // namespace

Parser::Parser(std::vector<Token> tokens, errors::ErrorReporter& errors) : tokens_(std::move(tokens)), errors_(errors) {}

const Token& Parser::peek() const { return tokens_[pos_]; }

const Token& Parser::peekNext() const {
    if (pos_ + 1 >= tokens_.size()) {
        return tokens_.back();
    }
    return tokens_[pos_ + 1];
}

Token Parser::advance() {
    Token tk = peek();
    if (peek().type != TokenType::Eof) {
        ++pos_;
    }
    return tk;
}

bool Parser::check(const TokenType type, const char* value) const {
    if (peek().type != type) {
        return false;
    }
    if (value != nullptr && peek().value != value) {
        return false;
    }
    return true;
}

bool Parser::match(const TokenType type, const char* value) {
    if (check(type, value)) {
        advance();
        return true;
    }
    return false;
}

Token Parser::expect(const TokenType type, const char* value, const char* message) {
    if (!check(type, value)) {
        addError(message, peek());
        throw errors::CompileError(message);
    }
    return advance();
}

void Parser::addError(const std::string& message, const Token& token) { errors_.addError("parser", message, token.line, token.col); }

std::unique_ptr<ast::Program> Parser::parseProgram() {
    auto program = std::make_unique<ast::Program>();
    while (match(TokenType::Import)) {
        const auto target = expect(TokenType::Id, nullptr, "Expected import target identifier after #import");
        program->imports.push_back(ast::ImportStmt {target.value});
    }
    while (!check(TokenType::Eof)) {
        program->functions.push_back(parseFunction());
    }
    return program;
}

ast::FunctionDecl Parser::parseFunction() {
    ast::FunctionDecl fn;
    fn.returnType = parseType();
    Token name;
    if (check(TokenType::Id) || check(TokenType::Keyword, "start")) {
        name = advance();
    } else {
        throw errors::CompileError("Expected function name");
    }
    fn.name = name.value;
    expect(TokenType::Punc, "(", "Expected '(' after function name");
    fn.params = parseParams();
    expect(TokenType::Punc, ")", "Expected ')' after params");
    fn.body = parseBlock();
    return fn;
}

std::vector<ast::Param> Parser::parseParams() {
    if (check(TokenType::Punc, ")")) {
        return {};
    }
    std::vector<ast::Param> out;
    out.push_back(parseParam());
    while (match(TokenType::Punc, ",")) {
        out.push_back(parseParam());
    }
    return out;
}

ast::Param Parser::parseParam() {
    ast::Param p;
    p.type = parseType();
    p.name = expect(TokenType::Id, nullptr, "Expected parameter name").value;
    return p;
}

ast::TypeNode Parser::parseType() {
    const Token tok = expect(TokenType::Datatype, nullptr, "Expected datatype");
    return ast::TypeNode {tok.value};
}

ast::Block Parser::parseBlock() {
    expect(TokenType::Punc, "{", "Expected '{' to start block");
    ast::Block block;
    while (!check(TokenType::Punc, "}")) {
        if (check(TokenType::Eof)) {
            throw errors::CompileError("Unterminated block");
        }
        block.statements.push_back(parseStatement());
    }
    expect(TokenType::Punc, "}", "Expected '}' to close block");
    return block;
}

std::unique_ptr<ast::Stmt> Parser::parseStatement() {
    if (check(TokenType::Datatype)) return parseDeclaration();
    if (check(TokenType::Keyword, "check")) return parseIfStmt();
    if (check(TokenType::Keyword, "loop")) return parseWhileStmt();
    if (check(TokenType::Keyword, "iterate")) return parseForStmt();
    if (check(TokenType::Keyword, "end")) return parseReturnStmt();
    if (check(TokenType::Keyword, "display") || check(TokenType::Keyword, "read")) return parseIoStmt();
    if (check(TokenType::Id)) {
        if (peekNext().type == TokenType::Punc && peekNext().value == "(") {
            auto exprStmt = std::make_unique<ast::ExprStmt>();
            exprStmt->expr = parseIdentifierUsage();
            expect(TokenType::Punc, ";", "Expected ';' after function call");
            return exprStmt;
        }
        return parseAssignment();
    }
    addError("Invalid statement", peek());
    throw errors::CompileError("Invalid statement");
}

std::unique_ptr<ast::Stmt> Parser::parseDeclaration() {
    auto stmt = std::make_unique<ast::DeclarationStmt>();
    stmt->type = parseType();
    stmt->name = expect(TokenType::Id, nullptr, "Expected variable name").value;
    if (match(TokenType::Punc, "[")) {
        auto size = std::make_unique<ast::NumberExpr>();
        size->value = expect(TokenType::IntLiteral, nullptr, "Expected integer array size").value;
        stmt->arraySize = std::move(size);
        expect(TokenType::Punc, "]", "Expected ']'");
    }
    if (match(TokenType::Op, "=")) {
        stmt->initializer = parseExpression();
    }
    expect(TokenType::Punc, ";", "Expected ';' after declaration");
    return stmt;
}

std::unique_ptr<ast::Stmt> Parser::parseAssignment() {
    auto stmt = std::make_unique<ast::AssignmentStmt>();
    stmt->target = parseIdentifierUsage();
    auto targetClone = cloneExpr(*stmt->target);
    const Token op = expect(TokenType::Op, nullptr, "Expected assignment operator");
    if (op.value == "=") {
        stmt->value = parseExpression();
    } else if (op.value == "+=" || op.value == "-=" || op.value == "*=" || op.value == "/=") {
        auto binary = std::make_unique<ast::BinaryExpr>();
        binary->left = std::move(targetClone);
        binary->op = op.value.substr(0, 1);
        binary->right = parseExpression();
        stmt->value = std::move(binary);
    } else {
        throw errors::CompileError("Unsupported assignment operator");
    }
    expect(TokenType::Punc, ";", "Expected ';' after assignment");
    return stmt;
}

std::unique_ptr<ast::Stmt> Parser::parseIfStmt() {
    expect(TokenType::Keyword, "check", "Expected 'check'");
    expect(TokenType::Punc, "(", "Expected '(' after check");
    auto stmt = std::make_unique<ast::IfStmt>();
    stmt->condition = parseExpression();
    expect(TokenType::Punc, ")", "Expected ')' after condition");
    stmt->thenBlock = parseBlock();
    if (match(TokenType::Keyword, "fallback")) {
        stmt->elseBlock = std::make_unique<ast::Block>(parseBlock());
    }
    return stmt;
}

std::unique_ptr<ast::Stmt> Parser::parseWhileStmt() {
    expect(TokenType::Keyword, "loop", "Expected 'loop'");
    expect(TokenType::Punc, "(", "Expected '(' after loop");
    auto stmt = std::make_unique<ast::WhileStmt>();
    stmt->condition = parseExpression();
    expect(TokenType::Punc, ")", "Expected ')' after condition");
    stmt->body = parseBlock();
    return stmt;
}

std::unique_ptr<ast::Stmt> Parser::parseForStmt() {
    expect(TokenType::Keyword, "iterate", "Expected 'iterate'");
    expect(TokenType::Punc, "(", "Expected '(' after iterate");
    auto stmt = std::make_unique<ast::ForStmt>();
    if (check(TokenType::Datatype)) {
        stmt->init.kind = "decl";
        stmt->init.type = parseType();
    } else {
        stmt->init.kind = "assign";
    }
    stmt->init.name = expect(TokenType::Id, nullptr, "Expected variable in iterate init").value;
    expect(TokenType::Op, "=", "Expected '=' in iterate init");
    stmt->init.value = parseExpression();
    expect(TokenType::Punc, ";", "Expected ';' in iterate init");
    stmt->condition = parseExpression();
    expect(TokenType::Punc, ";", "Expected ';' before iterate update");
    stmt->update.name = expect(TokenType::Id, nullptr, "Expected update identifier").value;
    if (match(TokenType::Op, "++")) {
        stmt->update.kind = "incdec";
        stmt->update.op = "++";
    } else if (match(TokenType::Op, "--")) {
        stmt->update.kind = "incdec";
        stmt->update.op = "--";
    } else {
        stmt->update.kind = "assign";
        expect(TokenType::Op, "=", "Expected '=' in iterate update");
        stmt->update.value = parseExpression();
    }
    expect(TokenType::Punc, ")", "Expected ')'");
    stmt->body = parseBlock();
    return stmt;
}

std::unique_ptr<ast::Stmt> Parser::parseReturnStmt() {
    expect(TokenType::Keyword, "end", "Expected 'end'");
    auto stmt = std::make_unique<ast::ReturnStmt>();
    stmt->value = parseExpression();
    expect(TokenType::Punc, ";", "Expected ';' after return");
    return stmt;
}

std::unique_ptr<ast::Stmt> Parser::parseIoStmt() {
    auto stmt = std::make_unique<ast::IOStmt>();
    const Token kw = expect(TokenType::Keyword, nullptr, "Expected IO keyword");
    stmt->op = kw.value;
    stmt->argument = parseExpression();
    expect(TokenType::Punc, ";", "Expected ';' after IO");
    return stmt;
}

std::unique_ptr<ast::Expr> Parser::parseExpression() { return parseLogicalOr(); }

std::unique_ptr<ast::Expr> Parser::parseLogicalOr() {
    auto expr = parseLogicalAnd();
    while (match(TokenType::Op, "||")) {
        auto bin = std::make_unique<ast::BinaryExpr>();
        bin->left = std::move(expr);
        bin->op = "||";
        bin->right = parseLogicalAnd();
        expr = std::move(bin);
    }
    return expr;
}

std::unique_ptr<ast::Expr> Parser::parseLogicalAnd() {
    auto expr = parseEquality();
    while (match(TokenType::Op, "&&")) {
        auto bin = std::make_unique<ast::BinaryExpr>();
        bin->left = std::move(expr);
        bin->op = "&&";
        bin->right = parseEquality();
        expr = std::move(bin);
    }
    return expr;
}

std::unique_ptr<ast::Expr> Parser::parseEquality() {
    auto expr = parseComparison();
    while (check(TokenType::Op, "==") || check(TokenType::Op, "!=")) {
        const auto op = advance();
        auto bin = std::make_unique<ast::BinaryExpr>();
        bin->left = std::move(expr);
        bin->op = op.value;
        bin->right = parseComparison();
        expr = std::move(bin);
    }
    return expr;
}

std::unique_ptr<ast::Expr> Parser::parseComparison() {
    auto expr = parseTerm();
    while (check(TokenType::Op, "<") || check(TokenType::Op, "<=") || check(TokenType::Op, ">") || check(TokenType::Op, ">=")) {
        const auto op = advance();
        auto bin = std::make_unique<ast::BinaryExpr>();
        bin->left = std::move(expr);
        bin->op = op.value;
        bin->right = parseTerm();
        expr = std::move(bin);
    }
    return expr;
}

std::unique_ptr<ast::Expr> Parser::parseTerm() {
    auto expr = parseFactor();
    while (check(TokenType::Op, "+") || check(TokenType::Op, "-")) {
        const auto op = advance();
        auto bin = std::make_unique<ast::BinaryExpr>();
        bin->left = std::move(expr);
        bin->op = op.value;
        bin->right = parseFactor();
        expr = std::move(bin);
    }
    return expr;
}

std::unique_ptr<ast::Expr> Parser::parseFactor() {
    auto expr = parseUnary();
    while (check(TokenType::Op, "*") || check(TokenType::Op, "/")) {
        const auto op = advance();
        auto bin = std::make_unique<ast::BinaryExpr>();
        bin->left = std::move(expr);
        bin->op = op.value;
        bin->right = parseUnary();
        expr = std::move(bin);
    }
    return expr;
}

std::unique_ptr<ast::Expr> Parser::parseUnary() {
    if (check(TokenType::Op, "!") || check(TokenType::Op, "-")) {
        const auto op = advance();
        auto unary = std::make_unique<ast::UnaryExpr>();
        unary->op = op.value;
        unary->operand = parseUnary();
        return unary;
    }
    return parsePrimary();
}

std::unique_ptr<ast::Expr> Parser::parsePrimary() {
    if (match(TokenType::IntLiteral) || match(TokenType::FloatLiteral)) {
        auto n = std::make_unique<ast::NumberExpr>();
        n->value = tokens_[pos_ - 1].value;
        return n;
    }
    if (match(TokenType::StringLiteral)) {
        auto s = std::make_unique<ast::StringExpr>();
        s->value = tokens_[pos_ - 1].value;
        return s;
    }
    if (match(TokenType::BoolLiteral)) {
        auto b = std::make_unique<ast::BoolExpr>();
        b->value = (tokens_[pos_ - 1].value == "true");
        return b;
    }
    if (check(TokenType::Id)) {
        return parseIdentifierUsage();
    }
    if (match(TokenType::Punc, "(")) {
        auto expr = parseExpression();
        expect(TokenType::Punc, ")", "Expected ')' after grouped expression");
        return expr;
    }
    addError("Expected expression", peek());
    throw errors::CompileError("Expected expression");
}

std::unique_ptr<ast::Expr> Parser::parseIdentifierUsage() {
    const auto id = expect(TokenType::Id, nullptr, "Expected identifier");
    if (match(TokenType::Punc, "(")) {
        return parseFunctionCall(id.value);
    }
    if (match(TokenType::Punc, "[")) {
        auto access = std::make_unique<ast::ArrayAccessExpr>();
        access->arrayName = id.value;
        access->index = parseExpression();
        expect(TokenType::Punc, "]", "Expected ']'");
        return access;
    }
    auto ident = std::make_unique<ast::IdentifierExpr>();
    ident->name = id.value;
    return ident;
}

std::unique_ptr<ast::FunctionCallExpr> Parser::parseFunctionCall(const std::string& callee) {
    auto call = std::make_unique<ast::FunctionCallExpr>();
    call->callee = callee;
    if (!check(TokenType::Punc, ")")) {
        call->arguments.push_back(parseExpression());
        while (match(TokenType::Punc, ",")) {
            call->arguments.push_back(parseExpression());
        }
    }
    expect(TokenType::Punc, ")", "Expected ')' after call");
    return call;
}

}  // namespace compiler::parser
