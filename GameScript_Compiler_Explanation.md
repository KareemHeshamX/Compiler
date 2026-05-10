# GameScript Compiler: Full Explanation

This document provides a comprehensive overview of the **GameScript** compiler, a Python-based toolchain that translates a custom domain-specific language (DSL) into executable machine code via C++ code generation.

## 1. High-Level Architecture

The compiler follows a traditional multi-stage pipeline, fully implemented in Python within `app.py`. It integrates a Graphical User Interface (GUI) to provide an Integrated Development Environment (IDE) experience.

### Compilation Pipeline:
1.  **Lexical Analysis (Lexer)**: Converts source text into a stream of tokens.
2.  **Syntax Analysis (Parser)**: Builds an Abstract Syntax Tree (AST) from tokens.
3.  **Semantic Analysis**: Validates types, scopes, and logic.
4.  **Code Generation**: Translates the GameScript AST into C++ source code.
5.  **Target Compilation**: Uses a system C++ compiler (`g++` or `clang++`) to build a native binary.
6.  **Execution**: Runs the binary and captures the output.

---

## 2. Language Specification (GameScript)

GameScript is designed with a syntax tailored for game logic, as defined in the [CFG for GameScript language.md](file:///c:/Users/karee/Downloads/FCI%20Projects/FINAL_COMPILER2/FINAL_COMPILER2/CFG%20for%20GameScript%20language.md).

### Key Syntax Features:
*   **Data Types**: 
    *   `score` (Integer)
    *   `value` (Double/Float)
    *   `player` (String)
    *   `state` (Boolean)
*   **Control Flow**:
    *   `check (...) { ... } fallback { ... }` (If/Else)
    *   `loop (...) { ... }` (While loop)
    *   `iterate (init; cond; update) { ... }` (For loop)
*   **Functions**: Declared with a return type, name, and parameters. The `start()` function acts as the entry point (mapping to C++ `main`).
*   **Keywords**: `display` (print), `read` (input), `end` (return), `#import engine`.

---

## 3. Component Deep Dive

### A. Lexical Analysis (`Lexer` class)
The lexer uses Python's `re` (regex) module. It defines a `token_spec` containing patterns for:
*   **Keywords**: `check`, `loop`, `iterate`, `display`, etc.
*   **Literals**: Strings (`"..."`), Floats, Integers, Booleans (`true`/`false`).
*   **Operators**: `==`, `!=`, `+=`, `++`, etc.
*   **Punctuation**: `{`, `}`, `(`, `)`, `;`, `,`.

It iterates through the source code, matching the longest possible pattern and yielding `Token` objects containing the type, value, and source location (line/column).

### B. Syntax Analysis (`Parser` class)
A **Recursive Descent Parser** that processes the token stream.
*   **AST Nodes**: Defined using Python `dataclasses` (e.g., `Program`, `FunctionDecl`, `IfStmt`, `BinaryExpr`).
*   **Precedence**: Implements mathematical operator precedence (e.g., multiplication before addition) by nesting method calls (`parse_expression` -> `parse_logical_or` -> ... -> `parse_primary`).
*   **Error Handling**: Raises `ParseError` with specific line/column information if the syntax violates the CFG.

### C. Semantic Analysis (`SemanticAnalyzer` class)
This stage ensures the program is logically sound before code generation.
*   **Scope Management**: Uses a stack of dictionaries to track variable declarations in different blocks (global vs. local).
*   **Type Checking**: 
    *   Ensures variables are declared before use.
    *   Validates that assignments match the variable's type.
    *   Checks that conditions in `check` and `loop` evaluate to the `state` (boolean) type.
    *   Detects redeclarations within the same scope.

### D. Code Generation (`CodeGenerator` class)
Instead of generating assembly directly, the compiler uses **Source-to-Source translation**.
*   **Mapping**: It maps GameScript types to C++ types:
    *   `score` -> `int`
    *   `value` -> `double`
    *   `player` -> `std::string`
    *   `state` -> `bool`
*   **Boilerplate**: Automatically adds `#include <iostream>`, `using namespace std;`, and wraps the GameScript `start()` function into C++ `int main()`.
*   **Control Flow**: Directly maps `check` to `if`, `loop` to `while`, and `iterate` to `for`.

### E. Execution Engine (`compile_and_run_gamescript` function)
This utility function manages the final steps:
1.  Writes the generated C++ code to a temporary `.cpp` file.
2.  Invokes `subprocess.run` to call `g++`.
3.  If compilation succeeds, it executes the resulting file.
4.  Captures `stdout` and `stderr` to return back to the IDE.

---

## 4. Integrated Development Environment (IDE)

The GUI is built using **Tkinter** and provides:
*   **Source Editor**: A text area with "GameScript" source input.
*   **Terminal Output**: A multi-section display showing:
    *   **Tokens Table**: Useful for debugging lexical issues.
    *   **AST Structure**: A pretty-printed tree showing how the compiler "understands" the code.
    *   **Semantic Errors**: Feedback on type mismatches or undeclared variables.
    *   **Generated C++**: The intermediate code produced.
    *   **Program Output**: The actual result of running the program.

## 5. Summary of Files
*   `app.py`: The main script containing the Lexer, Parser, Analyzer, Generator, and GUI.
*   `CFG for GameScript language.md`: The formal grammar definition.
*   `Compiler/`: Contains directory structure for potential C++ support files or tests.

---
*Created by Antigravity AI*
