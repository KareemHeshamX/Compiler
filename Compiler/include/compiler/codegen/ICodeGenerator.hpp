#pragma once

#include <string>

#include "compiler/ast/AstNodes.hpp"

namespace compiler::codegen {

class ICodeGenerator {
public:
    virtual ~ICodeGenerator() = default;
    virtual std::string generate(const ast::Program& program) = 0;
};

}  // namespace compiler::codegen
