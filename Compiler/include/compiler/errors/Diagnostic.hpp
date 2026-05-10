#pragma once

#include <string>
#include <vector>

namespace compiler::errors {

enum class Severity { Error, Warning };

struct Diagnostic {
    Severity severity {Severity::Error};
    std::string stage;
    std::string message;
    int line {0};
    int col {0};
};

using Diagnostics = std::vector<Diagnostic>;

}  // namespace compiler::errors
