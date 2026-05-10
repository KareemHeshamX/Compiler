#include "compiler/lexer/Lexer.hpp"

#include <cctype>
#include <regex>
#include <stdexcept>
#include <unordered_set>

namespace compiler::lexer {

namespace {
constexpr const char* kTokenPattern =
    R"((\s+)|(//[^\n]*)|(#\s*import)|("(?:\\.|[^"\\])*")|(\d+\.\d+)|(\d+)|(\+\+|--|\+=|-=|\*=|/=|==|!=|<=|>=|&&|\|\||[=+\-*/<>!])|([(){}\[\],;])|([A-Za-z_][A-Za-z0-9_]*))";
}

std::string tokenTypeName(const TokenType type) {
    switch (type) {
        case TokenType::Datatype: return "DATATYPE";
        case TokenType::Keyword: return "KEYWORD";
        case TokenType::BoolLiteral: return "BOOL";
        case TokenType::Id: return "ID";
        case TokenType::IntLiteral: return "INT";
        case TokenType::FloatLiteral: return "FLOAT";
        case TokenType::StringLiteral: return "STRING";
        case TokenType::Op: return "OP";
        case TokenType::Punc: return "PUNC";
        case TokenType::Import: return "IMPORT";
        case TokenType::Eof: return "EOF";
    }
    return "UNKNOWN";
}

Lexer::Lexer(const bool caseInsensitive) : caseInsensitive_(caseInsensitive) {}

std::vector<Token> Lexer::tokenize(const std::string& source) const {
    static const std::unordered_set<std::string> datatypes {"score", "value", "player", "state"};
    static const std::unordered_set<std::string> keywords {"check", "fallback", "loop", "iterate", "read", "display", "end", "start"};
    static const std::unordered_set<std::string> bools {"true", "false"};
    std::vector<Token> tokens;
    std::regex re(kTokenPattern);

    std::size_t pos = 0;
    int line = 1;
    int col = 1;
    while (pos < source.size()) {
        std::cmatch m;
        if (!std::regex_search(source.c_str() + pos, m, re, std::regex_constants::match_continuous)) {
            throw std::runtime_error("Lexer error near line " + std::to_string(line) + ", col " + std::to_string(col));
        }
        const std::string lexeme = m.str(0);
        auto advancePos = [&](const char c) {
            if (c == '\n') {
                ++line;
                col = 1;
            } else {
                ++col;
            }
        };
        if (m[1].matched || m[2].matched) {
            for (const char c : lexeme) {
                advancePos(c);
            }
            pos += lexeme.size();
            continue;
        }
        Token tk;
        tk.line = line;
        tk.col = col;
        tk.value = lexeme;
        if (m[3].matched) {
            tk.type = TokenType::Import;
        } else if (m[4].matched) {
            tk.type = TokenType::StringLiteral;
        } else if (m[5].matched) {
            tk.type = TokenType::FloatLiteral;
        } else if (m[6].matched) {
            tk.type = TokenType::IntLiteral;
        } else if (m[7].matched) {
            tk.type = TokenType::Op;
        } else if (m[8].matched) {
            tk.type = TokenType::Punc;
        } else {
            std::string id = lexeme;
            if (caseInsensitive_) {
                for (char& c : id) {
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                }
            }
            tk.value = id;
            if (datatypes.count(id) != 0U) {
                tk.type = TokenType::Datatype;
            } else if (keywords.count(id) != 0U) {
                tk.type = TokenType::Keyword;
            } else if (bools.count(id) != 0U) {
                tk.type = TokenType::BoolLiteral;
            } else {
                tk.type = TokenType::Id;
            }
        }
        tokens.push_back(std::move(tk));
        for (const char c : lexeme) {
            advancePos(c);
        }
        pos += lexeme.size();
    }

    tokens.push_back(Token {TokenType::Eof, "", line, col});
    return tokens;
}

}  // namespace compiler::lexer
