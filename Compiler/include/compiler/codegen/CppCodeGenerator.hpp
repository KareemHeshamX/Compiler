#pragma once

#include "compiler/codegen/CppStmtEmitter.hpp"
#include "compiler/codegen/ICodeGenerator.hpp"

namespace compiler::codegen {

class CppCodeGenerator : public ICodeGenerator {
public:
    std::string generate(const ast::Program& program) override;
};

}  // namespace compiler::codegen
