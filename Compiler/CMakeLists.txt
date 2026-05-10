cmake_minimum_required(VERSION 3.16)
project(GameScriptCompiler LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(compiler_lib
    src/lexer/Lexer.cpp
    src/ast/AstPrinter.cpp
    src/parser/Parser.cpp
    src/semantic/SemanticAnalyzer.cpp
    src/codegen/CodeWriter.cpp
    src/codegen/CppExprEmitter.cpp
    src/codegen/CppStmtEmitter.cpp
    src/codegen/CppCodeGenerator.cpp
    src/pipeline/CompilerPipeline.cpp
    src/errors/ErrorReporter.cpp
    src/utils/StringUtils.cpp
    src/utils/FileUtils.cpp
)

target_include_directories(compiler_lib PUBLIC include)
target_compile_options(compiler_lib PRIVATE -Wall -Wextra -Wpedantic)

add_executable(gamescriptc src/main.cpp)
target_link_libraries(gamescriptc PRIVATE compiler_lib)
