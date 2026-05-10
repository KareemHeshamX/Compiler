#pragma once

#include <string>

#include "compiler/codegen/ICodeGenerator.hpp"
#include "compiler/pipeline/CompilationResult.hpp"

namespace compiler::pipeline {

class CompilerPipeline {
public:
    explicit CompilerPipeline(codegen::ICodeGenerator& codeGenerator);
    CompilationResult compile(const std::string& source, bool compileCpp = false);

private:
    codegen::ICodeGenerator& codeGenerator_;
};

}  // namespace compiler::pipeline
