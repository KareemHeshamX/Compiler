#include "compiler/semantic/SymbolTable.hpp"

namespace compiler::semantic {

void SymbolTable::push() { scopes_.emplace_back(); }

void SymbolTable::pop() {
    if (!scopes_.empty()) {
        scopes_.pop_back();
    }
}

void SymbolTable::declare(const std::string& name, const std::string& dtype) {
    if (scopes_.empty()) {
        push();
    }
    scopes_.back()[name] = dtype;
}

std::string SymbolTable::lookup(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        const auto found = it->find(name);
        if (found != it->end()) {
            return found->second;
        }
    }
    return "";
}

}  // namespace compiler::semantic
