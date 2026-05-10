#pragma once

#include <stdexcept>
#include <string>

namespace compiler::errors {

class CompileError : public std::runtime_error {
public:
    explicit CompileError(const std::string& message) : std::runtime_error(message) {}
};

}  // namespace compiler::errors
