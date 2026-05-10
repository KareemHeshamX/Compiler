#pragma once

#include <string>
#include <vector>

namespace compiler::codegen {

class CodeWriter {
public:
    void emit(const std::string& line);
    void blank();
    void indent();
    void dedent();
    std::string str() const;

private:
    int indentLevel_ {0};
    std::vector<std::string> lines_;
};

}  // namespace compiler::codegen
