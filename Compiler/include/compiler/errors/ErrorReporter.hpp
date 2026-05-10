#pragma once

#include <string>

#include "compiler/errors/Diagnostic.hpp"

namespace compiler::errors {

class ErrorReporter {
public:
    void addError(const std::string& stage, const std::string& message, int line = 0, int col = 0);
    bool hasErrors() const;
    const Diagnostics& all() const;
    std::string format() const;
    void clear();

private:
    Diagnostics diagnostics_;
};

}  // namespace compiler::errors
