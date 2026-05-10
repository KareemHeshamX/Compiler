#include "compiler/errors/ErrorReporter.hpp"

#include <sstream>

namespace compiler::errors {

void ErrorReporter::addError(const std::string& stage, const std::string& message, const int line, const int col) {
    diagnostics_.push_back(Diagnostic {Severity::Error, stage, message, line, col});
}

bool ErrorReporter::hasErrors() const { return !diagnostics_.empty(); }

const Diagnostics& ErrorReporter::all() const { return diagnostics_; }

std::string ErrorReporter::format() const {
    std::ostringstream out;
    for (const auto& d : diagnostics_) {
        out << "[" << d.stage << "] " << d.message;
        if (d.line > 0) {
            out << " (line " << d.line << ", col " << d.col << ")";
        }
        out << '\n';
    }
    return out.str();
}

void ErrorReporter::clear() { diagnostics_.clear(); }

}  // namespace compiler::errors
