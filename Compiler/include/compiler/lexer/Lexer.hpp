#pragma once

#include <string>
#include <vector>

#include "compiler/lexer/Token.hpp"

namespace compiler::lexer {

class Lexer {
public:
    explicit Lexer(bool caseInsensitive = false);
    std::vector<Token> tokenize(const std::string& source) const;

private:
    bool caseInsensitive_ {false};
};

}  // namespace compiler::lexer
