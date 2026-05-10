#include "compiler/codegen/CodeWriter.hpp"

#include <sstream>

namespace compiler::codegen {

void CodeWriter::emit(const std::string& line) { lines_.push_back(std::string(static_cast<std::size_t>(indentLevel_) * 4U, ' ') + line); }

void CodeWriter::blank() { lines_.emplace_back(); }

void CodeWriter::indent() { ++indentLevel_; }

void CodeWriter::dedent() {
    if (indentLevel_ > 0) {
        --indentLevel_;
    }
}

std::string CodeWriter::str() const {
    std::ostringstream out;
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        out << lines_[i];
        if (i + 1 < lines_.size()) out << '\n';
    }
    return out.str();
}

}  // namespace compiler::codegen
