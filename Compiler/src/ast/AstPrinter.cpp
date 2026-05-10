#include "compiler/ast/AstPrinter.hpp"

#include <sstream>
#include <type_traits>

namespace compiler::ast {

namespace {

std::string ind(const int level) { return std::string(static_cast<std::size_t>(level) * 2U, ' '); }

void printExpr(const Expr& expr, std::ostringstream& out, const int level);
void printStmt(const Stmt& stmt, std::ostringstream& out, const int level);

void printExpr(const Expr& expr, std::ostringstream& out, const int level) {
    if (const auto* p = dynamic_cast<const IdentifierExpr*>(&expr)) {
        out << ind(level) << "Identifier(" << p->name << ")\n";
    } else if (const auto* p = dynamic_cast<const NumberExpr*>(&expr)) {
        out << ind(level) << "Number(" << p->value << ")\n";
    } else if (const auto* p = dynamic_cast<const StringExpr*>(&expr)) {
        out << ind(level) << "String(" << p->value << ")\n";
    } else if (const auto* p = dynamic_cast<const BoolExpr*>(&expr)) {
        out << ind(level) << "Bool(" << (p->value ? "true" : "false") << ")\n";
    } else if (const auto* p = dynamic_cast<const UnaryExpr*>(&expr)) {
        out << ind(level) << "Unary(" << p->op << ")\n";
        printExpr(*p->operand, out, level + 1);
    } else if (const auto* p = dynamic_cast<const BinaryExpr*>(&expr)) {
        out << ind(level) << "Binary(" << p->op << ")\n";
        printExpr(*p->left, out, level + 1);
        printExpr(*p->right, out, level + 1);
    } else if (const auto* p = dynamic_cast<const FunctionCallExpr*>(&expr)) {
        out << ind(level) << "Call(" << p->callee << ")\n";
        for (const auto& arg : p->arguments) {
            printExpr(*arg, out, level + 1);
        }
    } else if (const auto* p = dynamic_cast<const ArrayAccessExpr*>(&expr)) {
        out << ind(level) << "ArrayAccess(" << p->arrayName << ")\n";
        printExpr(*p->index, out, level + 1);
    }
}

void printBlock(const Block& block, std::ostringstream& out, const int level) {
    for (const auto& st : block.statements) {
        printStmt(*st, out, level);
    }
}

void printStmt(const Stmt& stmt, std::ostringstream& out, const int level) {
    if (const auto* p = dynamic_cast<const DeclarationStmt*>(&stmt)) {
        out << ind(level) << "Decl(" << p->type.name << " " << p->name << ")\n";
        if (p->initializer) {
            printExpr(*p->initializer, out, level + 1);
        }
    } else if (const auto* p = dynamic_cast<const AssignmentStmt*>(&stmt)) {
        out << ind(level) << "Assign\n";
        printExpr(*p->target, out, level + 1);
        printExpr(*p->value, out, level + 1);
    } else if (const auto* p = dynamic_cast<const IfStmt*>(&stmt)) {
        out << ind(level) << "If\n";
        printExpr(*p->condition, out, level + 1);
        printBlock(p->thenBlock, out, level + 1);
        if (p->elseBlock) {
            out << ind(level) << "Else\n";
            printBlock(*p->elseBlock, out, level + 1);
        }
    } else if (const auto* p = dynamic_cast<const WhileStmt*>(&stmt)) {
        out << ind(level) << "While\n";
        printExpr(*p->condition, out, level + 1);
        printBlock(p->body, out, level + 1);
    } else if (const auto* p = dynamic_cast<const ForStmt*>(&stmt)) {
        out << ind(level) << "For\n";
        printExpr(*p->condition, out, level + 1);
        printBlock(p->body, out, level + 1);
    } else if (const auto* p = dynamic_cast<const ReturnStmt*>(&stmt)) {
        out << ind(level) << "Return\n";
        printExpr(*p->value, out, level + 1);
    } else if (const auto* p = dynamic_cast<const IOStmt*>(&stmt)) {
        out << ind(level) << "IO(" << p->op << ")\n";
        printExpr(*p->argument, out, level + 1);
    } else if (const auto* p = dynamic_cast<const ExprStmt*>(&stmt)) {
        out << ind(level) << "ExprStmt\n";
        printExpr(*p->expr, out, level + 1);
    }
}

}  // namespace

std::string AstPrinter::print(const Program& program) {
    std::ostringstream out;
    out << "Program\n";
    for (const auto& imp : program.imports) {
        out << "  Import(" << imp.target << ")\n";
    }
    for (const auto& fn : program.functions) {
        out << "  Function(" << fn.returnType.name << " " << fn.name << ")\n";
        printBlock(fn.body, out, 2);
    }
    return out.str();
}

}  // namespace compiler::ast
