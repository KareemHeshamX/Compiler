#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace compiler::semantic {

class SymbolTable {
public:
    void push();
    void pop();
    void declare(const std::string& name, const std::string& dtype);
    std::string lookup(const std::string& name) const;

private:
    std::vector<std::unordered_map<std::string, std::string>> scopes_;
};

}  // namespace compiler::semantic
