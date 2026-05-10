#pragma once

#include <string>

#include "compiler/ast/AstNodes.hpp"

namespace compiler::ast {

class AstPrinter {
public:
    static std::string print(const Program& program);
};

}  // namespace compiler::ast
