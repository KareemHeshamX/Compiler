#include "compiler/pipeline/CompilerPipeline.hpp"

#include <exception>

#include "compiler/ast/AstPrinter.hpp"
#include "compiler/errors/ErrorReporter.hpp"
#include "compiler/lexer/Lexer.hpp"
#include "compiler/parser/Parser.hpp"
#include "compiler/semantic/SemanticAnalyzer.hpp"

namespace compiler::pipeline {

CompilerPipeline::CompilerPipeline(codegen::ICodeGenerator& codeGenerator) : codeGenerator_(codeGenerator) {}

CompilationResult CompilerPipeline::compile(const std::string& source, const bool compileCpp) {
    (void)compileCpp;
    CompilationResult out;
    errors::ErrorReporter reporter;
    try {
        lexer::Lexer lex;
        out.tokens = lex.tokenize(source);
        parser::Parser parser(out.tokens, reporter);
        const auto ast = parser.parseProgram();
        out.astText = ast::AstPrinter::print(*ast);
        semantic::SemanticAnalyzer sem(reporter);
        sem.analyze(*ast);
        out.generatedCpp = codeGenerator_.generate(*ast);
        out.success = !reporter.hasErrors();
    } catch (const std::exception& ex) {
        reporter.addError("pipeline", ex.what());
        out.success = false;
    }
    out.diagnostics = reporter.all();
    return out;
}

}  // namespace compiler::pipeline
