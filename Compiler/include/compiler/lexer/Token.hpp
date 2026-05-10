#pragma once

#include <string>

namespace compiler::lexer {

enum class TokenType {
    Datatype,
    Keyword,
    BoolLiteral,
    Id,
    IntLiteral,
    FloatLiteral,
    StringLiteral,
    Op,
    Punc,
    Import,
    Eof,
};

struct Token {
    TokenType type {};
    std::string value;
    int line {1};
    int col {1};
};

std::string tokenTypeName(TokenType type);

}  // namespace compiler::lexer
