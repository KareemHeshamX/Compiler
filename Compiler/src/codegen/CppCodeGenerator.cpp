#include "compiler/codegen/CppCodeGenerator.hpp"

namespace compiler::codegen {

std::string CppCodeGenerator::generate(const ast::Program& program) {
    CodeWriter writer;
    CppStmtEmitter stmt(writer);
    writer.emit("#include <iostream>");
    writer.emit("#include <string>");
    writer.emit("#include <vector>");
    writer.emit("#include <cstddef>");
    writer.blank();
    writer.emit("using namespace std;");
    writer.blank();
    for (const auto& imp : program.imports) {
        writer.emit("// import " + imp.target);
    }
    if (!program.imports.empty()) {
        writer.blank();
    }
    if (!program.functions.empty()) {
        writer.emit("// Forward declarations");
        for (const auto& function : program.functions) {
            writer.emit(stmt.functionSignature(function) + ";");
        }
        writer.blank();
    }
    for (const auto& function : program.functions) {
        writer.emit(stmt.functionSignature(function) + " {");
        writer.indent();
        stmt.emitBlock(function.body);
        writer.emit("return " + stmt.defaultValue(function.returnType.name) + ";");
        writer.dedent();
        writer.emit("}");
        writer.blank();
    }
    writer.emit("int main() {");
    writer.indent();
    writer.emit("ios::sync_with_stdio(false);");
    writer.emit("cin.tie(nullptr);");
    if (!program.functions.empty()) {
        writer.emit("return " + program.functions[0].name + "();");
    } else {
        writer.emit("return 0;");
    }
    writer.dedent();
    writer.emit("}");
    return writer.str();
}

}  // namespace compiler::codegen
