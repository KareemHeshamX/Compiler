#include <iostream>

#include "compiler/codegen/CppCodeGenerator.hpp"
#include "compiler/errors/ErrorReporter.hpp"
#include "compiler/pipeline/CompilerPipeline.hpp"
#include "compiler/utils/FileUtils.hpp"

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: gamescriptc <input-file>\n";
        return 1;
    }

    try {
        compiler::codegen::CppCodeGenerator generator;
        compiler::pipeline::CompilerPipeline pipeline(generator);
        const auto source = compiler::utils::readFile(argv[1]);
        const auto result = pipeline.compile(source, false);
        std::cout << "=== AST ===\n" << result.astText << "\n";
        if (!result.diagnostics.empty()) {
            std::cout << "=== Diagnostics ===\n";
            for (const auto& d : result.diagnostics) {
                std::cout << "[" << d.stage << "] " << d.message << "\n";
            }
        }
        std::cout << "=== GENERATED C++ ===\n" << result.generatedCpp << "\n";
        return result.success ? 0 : 2;
    } catch (const std::exception& ex) {
        std::cerr << "Fatal: " << ex.what() << "\n";
        return 3;
    }
}
