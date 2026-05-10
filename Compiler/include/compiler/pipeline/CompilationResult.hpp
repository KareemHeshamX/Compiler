#pragma once

#include <string>
#include <vector>

#include "compiler/errors/Diagnostic.hpp"
#include "compiler/lexer/Token.hpp"

namespace compiler::pipeline {

struct CompilationResult {
    std::vector<lexer::Token> tokens;
    std::string astText;
    errors::Diagnostics diagnostics;
    std::string generatedCpp;
    std::string stdoutText;
    std::string runtimeError;
    bool success {false};
};

}  // namespace compiler::pipeline
