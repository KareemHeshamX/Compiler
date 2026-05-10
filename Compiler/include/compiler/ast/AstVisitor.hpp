#pragma once

namespace compiler::ast {

class AstVisitor {
public:
    virtual ~AstVisitor() = default;
};

}  // namespace compiler::ast
