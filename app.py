import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import tkinter as tk
from dataclasses import dataclass, field
from tkinter import font as tkfont
from tkinter import scrolledtext
from typing import Any, Iterator, Optional


@dataclass(frozen=True)
class Token:
    type: str
    value: str
    line: int
    col: int


class LexerError(RuntimeError):
    """Raised when the lexer encounters an unexpected character."""


class Lexer:
    """Regex-based lexer for the custom DSL."""

    def __init__(self, *, case_insensitive: bool = False) -> None:
        """Create a lexer instance."""
        self.case_insensitive = case_insensitive

        self.datatypes = {"score", "value", "player", "state"}
        self.keywords = {
            "check",
            "fallback",
            "loop",
            "iterate",
            "read",
            "display",
            "end",
            "start",
        }
        self.bools = {"true", "false"}

        # Order matters: longer and more specific patterns come first.
        token_spec = [
            ("NEWLINE", r"\n"),
            ("SKIP", r"[ \t\r\f\v]+"),
            ("COMMENT_LINE", r"//[^\n]*"),
            ("COMMENT_BLOCK", r"/\*[\s\S]*?\*/"),
            ("DIRECTIVE", r"\#[\s]*[A-Za-z_]\w*"),
            ("STRING", r"\"(?:\\.|[^\"\\])*\""),
            ("FLOAT", r"(?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?|\d+(?:[eE][+-]?\d+)"),
            ("INT", r"\d+"),
            ("OP", r"==|!=|>=|<=|\+\+|--|\+=|-=|\*=|/=|&&|\|\||[=+\-*/<>!%]"),
            ("PUNC", r"[()\[\]{}$;,\.]"),
            ("ID", r"[A-Za-z_]\w*"),
            ("MISMATCH", r"."),
        ]

        self.master = re.compile(
            "|".join(f"(?P<{name}>{pattern})" for name, pattern in token_spec),
            re.MULTILINE,
        )

    def _norm(self, s: str) -> str:
        """Normalize a string for vocabulary lookups."""
        return s.lower() if self.case_insensitive else s

    def tokenize(self, code: object) -> Iterator[Token]:
        """Yield tokens from source code."""
        if not isinstance(code, str):
            raise TypeError(f"code must be str, got {type(code)!r}")

        line = 1
        line_start_index = 0

        for mo in self.master.finditer(code):
            kind = mo.lastgroup
            value = mo.group()
            start = mo.start()

            col = start - line_start_index + 1

            if kind == "NEWLINE":
                line += 1
                line_start_index = mo.end()
                continue

            if kind in ("SKIP", "COMMENT_LINE"):
                continue

            if kind == "COMMENT_BLOCK":
                # Count newlines inside block comments to keep positions correct.
                newlines = value.count("\n")
                if newlines:
                    line += newlines
                    line_start_index = mo.end() - (len(value) - value.rfind("\n") - 1)
                continue

            if kind == "MISMATCH":
                raise LexerError(
                    f"Error: unexpected character '{value}' at line {line}, column {col}"
                )

            if kind == "ID":
                v = self._norm(value)
                if v in self.bools:
                    kind = "BOOL"
                elif v in self.datatypes:
                    kind = "DATATYPE"
                elif v in self.keywords:
                    kind = "KEYWORD"

            if kind == "DIRECTIVE":
                if re.sub(r"\s+", "", self._norm(value)) == "#import":
                    kind = "IMPORT"

            yield Token(kind, value, line, col)


# -------------------- Parser + AST --------------------


class ParseError(SyntaxError):
    """Raised when the parser encounters invalid syntax."""


@dataclass
class Program:
    imports: list["ImportStmt"] = field(default_factory=list)
    functions: list["FunctionDecl"] = field(default_factory=list)


@dataclass
class ImportStmt:
    target: str


@dataclass
class TypeNode:
    name: str


@dataclass
class Param:
    type_node: TypeNode
    name: str


@dataclass
class Block:
    statements: list["Stmt"] = field(default_factory=list)


class Stmt:
    pass


@dataclass
class FunctionDecl:
    return_type: TypeNode
    name: str
    params: list[Param]
    body: Block


@dataclass
class DeclarationStmt(Stmt):
    type_node: TypeNode
    name: str
    initializer: Optional["Expr"] = None
    array_size: Optional["NumberExpr"] = None


@dataclass
class AssignmentStmt(Stmt):
    target: "Expr"  # IdentifierExpr | ArrayAccessExpr
    value: "Expr"


@dataclass
class IfStmt(Stmt):
    condition: "Expr"
    then_block: Block
    else_block: Optional[Block]


@dataclass
class WhileStmt(Stmt):
    condition: "Expr"
    body: Block


@dataclass
class ForInit:
    kind: str  # decl|assign
    type_node: Optional[TypeNode]
    name: str
    value: "Expr"


@dataclass
class ForUpdate:
    kind: str  # assign|incdec
    name: str
    value: Optional["Expr"] = None
    op: Optional[str] = None


@dataclass
class ForStmt(Stmt):
    init: ForInit
    condition: "Expr"
    update: ForUpdate
    body: Block


@dataclass
class ReturnStmt(Stmt):
    value: "Expr"


@dataclass
class IOStmt(Stmt):
    op: str  # display|read
    argument: "Expr"


@dataclass
class ExprStmt(Stmt):
    expr: "Expr"


class Expr:
    pass


@dataclass
class IdentifierExpr(Expr):
    name: str


@dataclass
class NumberExpr(Expr):
    value: str


@dataclass
class StringExpr(Expr):
    value: str


@dataclass
class BoolExpr(Expr):
    value: bool


@dataclass
class UnaryExpr(Expr):
    op: str
    operand: Expr


@dataclass
class BinaryExpr(Expr):
    left: Expr
    op: str
    right: Expr


@dataclass
class FunctionCallExpr(Expr):
    callee: str
    arguments: list[Expr]


@dataclass
class ArrayAccessExpr(Expr):
    array_name: str
    index: Expr


class Parser:
    def __init__(self, tokens: list[Token]) -> None:
        self.tokens = tokens + [Token("EOF", "", tokens[-1].line if tokens else 1, tokens[-1].col if tokens else 1)]
        self.pos = 0

    # ---------- helpers ----------
    def _peek(self) -> Token:
        return self.tokens[self.pos]

    def _peek_next(self) -> Token:
        return self.tokens[self.pos + 1] if self.pos + 1 < len(self.tokens) else self.tokens[-1]

    def _advance(self) -> Token:
        tok = self._peek()
        if self._peek().type != "EOF":
            self.pos += 1
        return tok

    def _check(self, typ: str, value: Optional[str] = None) -> bool:
        tok = self._peek()
        if tok.type != typ:
            return False
        if value is not None and tok.value != value:
            return False
        return True

    def _match(self, typ: str, value: Optional[str] = None) -> bool:
        if self._check(typ, value):
            self._advance()
            return True
        return False

    def _expect(self, typ: str, value: Optional[str], msg: str) -> Token:
        if self._check(typ, value):
            return self._advance()
        self._error(msg)
        raise AssertionError("unreachable")

    def _error(self, msg: str) -> None:
        t = self._peek()
        raise ParseError(f"Parser error at line {t.line}, col {t.col}: {msg}. Found {t.type}('{t.value}')")

    # ---------- grammar ----------
    def parse_program(self) -> Program:
        imports: list[ImportStmt] = []
        while self._match("IMPORT"):
            self._expect("ID", None, "Expected import target identifier after #import")
            target = self.tokens[self.pos - 1].value
            imports.append(ImportStmt(target=target))

        functions: list[FunctionDecl] = []
        while not self._check("EOF"):
            functions.append(self.parse_function())
        return Program(imports=imports, functions=functions)

    def parse_function(self) -> FunctionDecl:
        ret = self.parse_type()
        name_tok = self._expect_any_identifier_or_start("Expected function name")
        self._expect("PUNC", "(", "Expected '(' after function name")
        params = self.parse_params()
        self._expect("PUNC", ")", "Expected ')' after params")
        body = self.parse_block()
        return FunctionDecl(return_type=ret, name=name_tok.value, params=params, body=body)

    def parse_params(self) -> list[Param]:
        if self._check("PUNC", ")"):
            return []
        items = [self.parse_param()]
        while self._match("PUNC", ","):
            items.append(self.parse_param())
        return items

    def parse_param(self) -> Param:
        t = self.parse_type()
        name = self._expect("ID", None, "Expected parameter name").value
        return Param(type_node=t, name=name)

    def parse_type(self) -> TypeNode:
        tok = self._expect("DATATYPE", None, "Expected datatype (score|value|player|state)")
        return TypeNode(tok.value)

    def parse_block(self) -> Block:
        self._expect("PUNC", "{", "Expected '{' to start block")
        stmts: list[Stmt] = []
        while not self._check("PUNC", "}"):
            if self._check("EOF"):
                self._error("Unterminated block (missing '}')")
            stmts.append(self.parse_statement())
        self._expect("PUNC", "}", "Expected '}' to close block")
        return Block(stmts)

    def parse_statement(self) -> Stmt:
        if self._check("DATATYPE"):
            return self.parse_declaration()
        if self._check("KEYWORD", "check"):
            return self.parse_if_stmt()
        if self._check("KEYWORD", "loop"):
            return self.parse_while_stmt()
        if self._check("KEYWORD", "iterate"):
            return self.parse_for_stmt()
        if self._check("KEYWORD", "end"):
            return self.parse_return_stmt()
        if self._check("KEYWORD", "display") or self._check("KEYWORD", "read"):
            return self.parse_io_stmt()
        if self._check("ID"):
            if self._peek_next().type == "PUNC" and self._peek_next().value == "(":
                call = self.parse_function_call()
                self._expect("PUNC", ";", "Expected ';' after function call")
                return ExprStmt(call)
            return self.parse_assignment()
        self._error("Invalid statement")
        raise AssertionError("unreachable")

    def parse_declaration(self) -> DeclarationStmt:
        dtype = self.parse_type()
        ident = self._expect("ID", None, "Expected identifier in declaration").value
        if self._match("PUNC", ";"):
            return DeclarationStmt(dtype, ident)
        if self._match("OP", "="):
            init = self.parse_expression()
            self._expect("PUNC", ";", "Expected ';' after declaration initializer")
            return DeclarationStmt(dtype, ident, initializer=init)
        if self._match("PUNC", "["):
            size = self.parse_number()
            self._expect("PUNC", "]", "Expected ']' after array size")
            self._expect("PUNC", ";", "Expected ';' after array declaration")
            return DeclarationStmt(dtype, ident, array_size=size)
        self._error("Expected ';', '=' or '[' after declaration identifier")
        raise AssertionError("unreachable")

    def parse_assignment(self) -> AssignmentStmt:
        if self._check("ID") and self._peek_next().type == "PUNC" and self._peek_next().value == "[":
            target: Expr = self.parse_array_access()
        else:
            target = IdentifierExpr(self._expect("ID", None, "Expected identifier").value)

        op_tok = self._expect("OP", None, "Expected assignment operator")
        if op_tok.value not in {"=", "+=", "-=", "*=", "/="}:
            self._error("Expected assignment operator (=, +=, -=, *=, /=)")
        value = self.parse_expression()
        self._expect("PUNC", ";", "Expected ';' after assignment")

        # Normalize compound assignments: a += x -> a = a + x
        if op_tok.value != "=":
            op_map = {"+=": "+", "-=": "-", "*=": "*", "/=": "/"}
            value = BinaryExpr(left=target, op=op_map[op_tok.value], right=value)
        return AssignmentStmt(target=target, value=value)

    def parse_io_stmt(self) -> IOStmt:
        if self._match("KEYWORD", "display"):
            arg = self.parse_expression()
            self._expect("PUNC", ";", "Expected ';' after display")
            return IOStmt("display", arg)
        self._expect("KEYWORD", "read", "Expected read/display statement")
        ident = IdentifierExpr(self._expect("ID", None, "Expected identifier after read").value)
        self._expect("PUNC", ";", "Expected ';' after read")
        return IOStmt("read", ident)

    def parse_if_stmt(self) -> IfStmt:
        self._expect("KEYWORD", "check", "Expected 'check'")
        self._expect("PUNC", "(", "Expected '(' after check")
        cond = self.parse_expression()
        self._expect("PUNC", ")", "Expected ')' after condition")
        then_block = self.parse_block()
        else_block = self.parse_block() if self._match("KEYWORD", "fallback") else None
        return IfStmt(cond, then_block, else_block)

    def parse_while_stmt(self) -> WhileStmt:
        self._expect("KEYWORD", "loop", "Expected 'loop'")
        self._expect("PUNC", "(", "Expected '(' after loop")
        cond = self.parse_expression()
        self._expect("PUNC", ")", "Expected ')' after condition")
        body = self.parse_block()
        return WhileStmt(cond, body)

    def parse_for_stmt(self) -> ForStmt:
        self._expect("KEYWORD", "iterate", "Expected 'iterate'")
        self._expect("PUNC", "(", "Expected '(' after iterate")
        init = self.parse_for_init()
        self._expect("PUNC", ";", "Expected ';' after for-init")
        cond = self.parse_expression()
        self._expect("PUNC", ";", "Expected ';' after for-condition")
        update = self.parse_for_update()
        self._expect("PUNC", ")", "Expected ')' after for-update")
        body = self.parse_block()
        return ForStmt(init, cond, update, body)

    def parse_for_init(self) -> ForInit:
        if self._check("DATATYPE"):
            t = self.parse_type()
            name = self._expect("ID", None, "Expected identifier in for declaration").value
            self._expect("OP", "=", "Expected '=' in for declaration")
            value = self.parse_expression()
            return ForInit(kind="decl", type_node=t, name=name, value=value)
        assign = self.parse_assignment_no_semicolon()
        assign_name = assign.target.name if isinstance(assign.target, IdentifierExpr) else assign.target.array_name
        return ForInit(kind="assign", type_node=None, name=assign_name, value=assign.value)

    def parse_for_update(self) -> ForUpdate:
        ident = self._expect("ID", None, "Expected identifier in for update").value
        if self._match("OP", "++"):
            return ForUpdate(kind="incdec", name=ident, op="++")
        if self._match("OP", "--"):
            return ForUpdate(kind="incdec", name=ident, op="--")
        self._expect("OP", "=", "Expected '=', '++', or '--' in for update")
        value = self.parse_expression()
        return ForUpdate(kind="assign", name=ident, value=value)

    def parse_assignment_no_semicolon(self) -> AssignmentStmt:
        name = self._expect("ID", None, "Expected identifier in assignment").value
        self._expect("OP", "=", "Expected '=' in assignment")
        value = self.parse_expression()
        return AssignmentStmt(target=IdentifierExpr(name), value=value)

    def parse_return_stmt(self) -> ReturnStmt:
        self._expect("KEYWORD", "end", "Expected 'end'")
        value = self.parse_expression()
        self._expect("PUNC", ";", "Expected ';' after return")
        return ReturnStmt(value)

    def parse_function_call(self) -> FunctionCallExpr:
        name = self._expect("ID", None, "Expected function identifier").value
        self._expect("PUNC", "(", "Expected '(' after function identifier")
        args = self.parse_arguments()
        self._expect("PUNC", ")", "Expected ')' after arguments")
        return FunctionCallExpr(name, args)

    def parse_arguments(self) -> list[Expr]:
        if self._check("PUNC", ")"):
            return []
        args = [self.parse_expression()]
        while self._match("PUNC", ","):
            args.append(self.parse_expression())
        return args

    def parse_array_access(self) -> ArrayAccessExpr:
        name = self._expect("ID", None, "Expected array identifier").value
        self._expect("PUNC", "[", "Expected '[' after array identifier")
        idx = self.parse_expression()
        self._expect("PUNC", "]", "Expected ']' after array index")
        return ArrayAccessExpr(name, idx)

    # ----- expressions with precedence -----
    def parse_expression(self) -> Expr:
        return self.parse_logical_or()

    def parse_logical_or(self) -> Expr:
        expr = self.parse_logical_and()
        while self._match("OP", "||"):
            right = self.parse_logical_and()
            expr = BinaryExpr(expr, "||", right)
        return expr
        def parse_logical_and(self) -> Expr:
                expr = self.parse_equality()
        while self._match("OP", "&&"):
            right = self.parse_equality()
    

    def parse_logical_and(self) -> Expr:
        expr = self.parse_equality()
        while self._match("OP", "&&"):
            right = self.parse_equality()
            expr = BinaryExpr(expr, "&&", right)
        return expr

    def parse_equality(self) -> Expr:
        expr = self.parse_relational()
        while self._check("OP") and self._peek().value in ("==", "!="):
            op = self._advance().value
            right = self.parse_relational()
            expr = BinaryExpr(expr, op, right)
        return expr

    def parse_relational(self) -> Expr:
        expr = self.parse_arith()
        while self._check("OP") and self._peek().value in ("<", ">", "<=", ">="):
            op = self._advance().value
            right = self.parse_arith()
            expr = BinaryExpr(expr, op, right)
        return expr

    def parse_arith(self) -> Expr:
        expr = self.parse_term()
        while self._check("OP") and self._peek().value in ("+", "-"):
            op = self._advance().value
            right = self.parse_term()
            expr = BinaryExpr(expr, op, right)
        return expr

    def parse_term(self) -> Expr:
        expr = self.parse_unary()
        while self._check("OP") and self._peek().value in ("*", "/"):
            op = self._advance().value
            right = self.parse_unary()
            expr = BinaryExpr(expr, op, right)
        return expr

    def parse_unary(self) -> Expr:
        if self._check("OP") and self._peek().value in ("!", "+", "-"):
            op = self._advance().value
            return UnaryExpr(op, self.parse_unary())
        return self.parse_primary()

    def parse_primary(self) -> Expr:
        if self._match("INT") or self._match("FLOAT"):
            return NumberExpr(self.tokens[self.pos - 1].value)
        if self._match("STRING"):
            return StringExpr(self.tokens[self.pos - 1].value)
        if self._match("BOOL"):
            return BoolExpr(self.tokens[self.pos - 1].value.lower() == "true")
        if self._match("PUNC", "("):
            expr = self.parse_expression()
            self._expect("PUNC", ")", "Expected ')' after expression")
            return expr
        if self._check("ID") and self._peek_next().type == "PUNC" and self._peek_next().value == "(":
            return self.parse_function_call()
        if self._check("ID") and self._peek_next().type == "PUNC" and self._peek_next().value == "[":
            return self.parse_array_access()
        if self._match("ID"):
            return IdentifierExpr(self.tokens[self.pos - 1].value)
        self._error("Expected primary expression")
        raise AssertionError("unreachable")

    def parse_number(self) -> NumberExpr:
        if self._match("INT") or self._match("FLOAT"):
            return NumberExpr(self.tokens[self.pos - 1].value)
        self._error("Expected number literal")
        raise AssertionError("unreachable")

    def _expect_any_identifier_or_start(self, msg: str) -> Token:
        if self._check("ID"):
            return self._advance()
        if self._check("KEYWORD", "start"):
            return self._advance()
        self._error(msg)
        raise AssertionError("unreachable")


def pretty_ast(node: Any, indent: int = 0) -> str:
    pad = "  " * indent
    if node is None:
        return f"{pad}None"
    if isinstance(node, list):
        if not node:
            return f"{pad}[]"
        lines = [f"{pad}["]
        for item in node:
            lines.append(pretty_ast(item, indent + 1) + ",")
        lines.append(f"{pad}]")
        return "\n".join(lines)
    if hasattr(node, "__dataclass_fields__"):
        lines = [f"{pad}{node.__class__.__name__}("]
        for name in node.__dataclass_fields__:
            lines.append(f"{'  ' * (indent + 1)}{name}=")
            lines.append(pretty_ast(getattr(node, name), indent + 2) + ",")
        lines.append(f"{pad})")
        return "\n".join(lines)
    return f"{pad}{repr(node)}"


def parse_gamescript(code: str, *, case_insensitive: bool = False) -> Program:
    lexer = Lexer(case_insensitive=case_insensitive)
    tokens = list(lexer.tokenize(code))
    parser = Parser(tokens)
    return parser.parse_program()

# -------------------- Semantic Analyzer --------------------

class SemanticError(Exception):
    pass


class SemanticAnalyzer:
    def __init__(self):
        # Scope stack: index 0 is the global scope.
        self.scopes = [{}]
        self.errors = []

    def error(self, msg):
        self.errors.append(msg)

    def enter_scope(self):
        self.scopes.append({})

    def exit_scope(self):
        # Keep the global scope alive.
        if len(self.scopes) > 1:
            self.scopes.pop()

    def current_scope(self):
        return self.scopes[-1]

    def lookup(self, name):
        # Search from innermost scope back to global scope.
        for scope in reversed(self.scopes):
            if name in scope:
                return scope[name]
        return None

    # entry point
    def analyze(self, program: Program):
        for func in program.functions:
            self.visit_function(func)

        return self.errors

    # ---------------- Functions ----------------
    def visit_function(self, func: FunctionDecl):
        self.enter_scope()

        # parameters
        for param in func.params:
            name = param.name
            dtype = param.type_node.name

            if name in self.current_scope():
                self.error(f"Parameter '{name}' already declared")
            else:
                self.current_scope()[name] = dtype

        # body
        for stmt in func.body.statements:
            self.visit_statement(stmt)
        self.exit_scope()

    # ---------------- Statements ----------------
    def visit_statement(self, stmt):

        # Declaration
        if isinstance(stmt, DeclarationStmt):
            name = stmt.name
            dtype = stmt.type_node.name

            if name in self.current_scope():
                self.error(f"Variable '{name}' already declared")
            else:
                self.current_scope()[name] = dtype

            if stmt.initializer:
                expr_type = self.visit_expr(stmt.initializer)
                if expr_type and expr_type != dtype:
                    self.error(f"Type mismatch in initialization of '{name}'")

        # Assignment
        elif isinstance(stmt, AssignmentStmt):
            if isinstance(stmt.target, IdentifierExpr):
                name = stmt.target.name

                var_type = self.lookup(name)
                if var_type is None:
                    self.error(f"Variable '{name}' not declared")
                    return

                value_type = self.visit_expr(stmt.value)

                if value_type and var_type != value_type:
                    self.error(f"Type mismatch in assignment to '{name}'")
            elif isinstance(stmt.target, ArrayAccessExpr):
                name = stmt.target.array_name
                var_type = self.lookup(name)
                if var_type is None:
                    self.error(f"Array '{name}' not declared")
                    return
                self.visit_expr(stmt.target.index)
                value_type = self.visit_expr(stmt.value)
                if value_type and var_type != value_type:
                    self.error(f"Type mismatch in assignment to '{name}'")

        # If
        elif isinstance(stmt, IfStmt):
            cond_type = self.visit_expr(stmt.condition)
            if cond_type != "state":
                self.error("Condition in 'check' must be boolean")

            self.enter_scope()
            for s in stmt.then_block.statements:
                self.visit_statement(s)
            self.exit_scope()

            if stmt.else_block:
                self.enter_scope()
                for s in stmt.else_block.statements:
                    self.visit_statement(s)
                self.exit_scope()

        # While
        elif isinstance(stmt, WhileStmt):
            cond_type = self.visit_expr(stmt.condition)
            if cond_type != "state":
                self.error("Condition in 'loop' must be boolean")

            self.enter_scope()
            for s in stmt.body.statements:
                self.visit_statement(s)
            self.exit_scope()

        # For
        elif isinstance(stmt, ForStmt):
            self.enter_scope()

            if stmt.init.kind == "decl":
                if stmt.init.name in self.current_scope():
                    self.error(f"Variable '{stmt.init.name}' already declared")
                else:
                    self.current_scope()[stmt.init.name] = stmt.init.type_node.name
                init_type = self.visit_expr(stmt.init.value)
                if init_type and init_type != stmt.init.type_node.name:
                    self.error(f"Type mismatch in initialization of '{stmt.init.name}'")
            else:
                var_type = self.lookup(stmt.init.name)
                if var_type is None:
                    self.error(f"Variable '{stmt.init.name}' not declared")
                else:
                    value_type = self.visit_expr(stmt.init.value)
                    if value_type and var_type != value_type:
                        self.error(f"Type mismatch in assignment to '{stmt.init.name}'")

            cond_type = self.visit_expr(stmt.condition)
            if cond_type != "state":
                self.error("Condition in 'iterate' must be boolean")

            if stmt.update.kind == "assign":
                var_type = self.lookup(stmt.update.name)
                if var_type is None:
                    self.error(f"Variable '{stmt.update.name}' not declared")
                else:
                    value_type = self.visit_expr(stmt.update.value)
                    if value_type and var_type != value_type:
                        self.error(f"Type mismatch in assignment to '{stmt.update.name}'")
            else:
                if self.lookup(stmt.update.name) is None:
                    self.error(f"Variable '{stmt.update.name}' not declared")

            for s in stmt.body.statements:
                self.visit_statement(s)
            self.exit_scope()

        # IO
        elif isinstance(stmt, IOStmt):
            self.visit_expr(stmt.argument)

        # Return
        elif isinstance(stmt, ReturnStmt):
            self.visit_expr(stmt.value)

        # Expression statement
        elif isinstance(stmt, ExprStmt):
            self.visit_expr(stmt.expr)

    # ---------------- Expressions ----------------
    def visit_expr(self, expr):

        if isinstance(expr, NumberExpr):
            if "." in expr.value or "e" in expr.value.lower():
                return "value"
            return "score"

        if isinstance(expr, StringExpr):
            return "player"

        if isinstance(expr, BoolExpr):
            return "state"

        if isinstance(expr, IdentifierExpr):
            name = expr.name
            dtype = self.lookup(name)
            if dtype is None:
                self.error(f"Variable '{name}' not declared")
                return None
            return dtype

        if isinstance(expr, BinaryExpr):
            left = self.visit_expr(expr.left)
            right = self.visit_expr(expr.right)

            if left != right:
                self.error("Type mismatch in expression")

            # logical operators → boolean
            if expr.op in ["&&", "||", "==", "!=", "<", ">", "<=", ">="]:
                return "state"

            return left

        if isinstance(expr, UnaryExpr):
            return self.visit_expr(expr.operand)

        if isinstance(expr, FunctionCallExpr):
            for arg in expr.arguments:
                self.visit_expr(arg)
            return None

        if isinstance(expr, ArrayAccessExpr):
            name = expr.array_name
            dtype = self.lookup(name)
            if dtype is None:
                self.error(f"Array '{name}' not declared")
                return None
            self.visit_expr(expr.index)
            return dtype

        return None


# -------------------- C++ Code Generation --------------------

class CodeGenerator:
    """
    Walks the existing GameScript AST and emits C++ source as plain text.

    Keeps output style predictable for classroom use and maps builtins to iostream.
    """

    _TYPE_MAP = {
        "score": "int",
        "value": "double",
        "player": "string",
        "state": "bool",
    }
    _TYPE_DEFAULTS = {
        "score": "0",
        "value": "0.0",
        "player": '""',
        "state": "false",
    }

    def __init__(self) -> None:
        self.indent_level = 0
        self.lines: list[str] = []

    def _ind(self) -> str:
        return "    " * self.indent_level

    def _emit(self, line: str) -> None:
        """Append one full line respecting the current indentation level."""
        self.lines.append(self._ind() + line)

    def generate(self, program: Program) -> str:
        """Produce runnable C++ source, mapping GameScript start() to C++ main()."""
        self.indent_level = 0
        self.lines = []
        self._emit("#include <iostream>")
        self._emit("#include <string>")
        self._emit("#include <vector>")
        self._emit("#include <cstddef>")
        self._emit("")
        self._emit("using namespace std;")
        self._emit("")
        # Imports in GameScript are notes only; preserve them as comments.
        for imp in program.imports:
            self._emit(f"// import {imp.target}")
        if program.imports:
            self._emit("")
        for func in program.functions:
            self._gen_function(func)
            self._emit("")
        if not any(self._is_start_function(f) for f in program.functions):
            # Fallback keeps generated C++ runnable even when no start() exists.
            self._emit("int main() {")
            self.indent_level += 1
            self._emit("return 0;")
            self.indent_level -= 1
            self._emit("}")
        return "\n".join(self.lines)

    def _cpp_type(self, dtype: str) -> str:
        return self._TYPE_MAP.get(dtype, "int")

    def _default_for_type(self, dtype: str) -> str:
        return self._TYPE_DEFAULTS.get(dtype, "0")

    def _function_signature(self, func: FunctionDecl) -> str:
        if self._is_start_function(func):
            return "int main()"
        ret = self._cpp_type(func.return_type.name)
        params = ", ".join(f"{self._cpp_type(p.type_node.name)} {p.name}" for p in func.params)
        return f"{ret} {func.name}({params})"

    def _is_start_function(self, func: FunctionDecl) -> bool:
        return func.name == "start"
    

    def _gen_function(self, func: FunctionDecl) -> None:
        self._emit(f"{self._function_signature(func)} {{")
        self.indent_level += 1
        default_return = "0" if self._is_start_function(func) else self._default_for_type(func.return_type.name)
        if not func.body.statements:
            self._emit(f"return {default_return};")
        else:
            for stmt in func.body.statements:
                self._gen_statement(stmt)
            # Avoid emitting duplicate returns when function already ends with explicit return.
            if not isinstance(func.body.statements[-1], ReturnStmt):
                self._emit(f"return {default_return};")
        self.indent_level -= 1
        self._emit("}")

    def _block_needs_pass(self, block: Block) -> bool:
        return len(block.statements) == 0

    def _gen_block(self, block: Block) -> None:
        if self._block_needs_pass(block):
            self._emit(";")
            return
        for stmt in block.statements:
            self._gen_statement(stmt)

    def _gen_statement(self, stmt: Stmt) -> None:
        if isinstance(stmt, DeclarationStmt):
            dtype = stmt.type_node.name
            cpp_type = self._cpp_type(dtype)
            if stmt.array_size is not None:
                size_lit = stmt.array_size.value
                self._emit(f"vector<{cpp_type}> {stmt.name}(static_cast<size_t>({size_lit}));")
                return
            if stmt.initializer is not None:
                self._emit(f"{cpp_type} {stmt.name} = {self._gen_expr(stmt.initializer)};")
            else:
                self._emit(f"{cpp_type} {stmt.name} = {self._default_for_type(dtype)};")
            return

        if isinstance(stmt, AssignmentStmt):
            lhs = self._gen_lvalue(stmt.target)
            self._emit(f"{lhs} = {self._gen_expr(stmt.value)};")
            return

        if isinstance(stmt, IfStmt):
            self._emit(f"if ({self._gen_expr(stmt.condition)}) {{")
            self.indent_level += 1
            self._gen_block(stmt.then_block)
            self.indent_level -= 1
            self._emit("}")
            if stmt.else_block is not None:
                self._emit("else {")
                self.indent_level += 1
                self._gen_block(stmt.else_block)
                self.indent_level -= 1
                self._emit("}")
            return

        if isinstance(stmt, WhileStmt):
            self._emit(f"while ({self._gen_expr(stmt.condition)}) {{")
            self.indent_level += 1
            self._gen_block(stmt.body)
            self.indent_level -= 1
            self._emit("}")
            return

        if isinstance(stmt, ForStmt):
            self._emit_for(stmt)
            return

        if isinstance(stmt, ReturnStmt):
            self._emit(f"return {self._gen_expr(stmt.value)};")
            return

        if isinstance(stmt, IOStmt):
            if stmt.op == "display":
                self._emit(f"cout << {self._gen_expr(stmt.argument)} << endl;")
            elif stmt.op == "read":
                ident = (
                    stmt.argument.name
                    if isinstance(stmt.argument, IdentifierExpr)
                    else self._gen_expr(stmt.argument)
                )
                self._emit(f"cin >> {ident};")
            return

        if isinstance(stmt, ExprStmt):
            self._emit(f"{self._gen_expr(stmt.expr)};")
            return

        raise TypeError(f"Unsupported statement node: {type(stmt)!r}")

    def _emit_for(self, stmt: ForStmt) -> None:
        """Translate iterate(init; cond; update) directly to a C++ for-loop."""
        if stmt.init.kind == "decl":
            init = f"{self._cpp_type(stmt.init.type_node.name)} {stmt.init.name} = {self._gen_expr(stmt.init.value)}"
        else:
            init = f"{stmt.init.name} = {self._gen_expr(stmt.init.value)}"

        update = ""
        if stmt.update.kind == "assign" and stmt.update.value is not None:
            update = f"{stmt.update.name} = {self._gen_expr(stmt.update.value)}"
        elif stmt.update.kind == "incdec":
            update = f"{stmt.update.name}{stmt.update.op}"

        self._emit(f"for ({init}; {self._gen_expr(stmt.condition)}; {update}) {{")
        self.indent_level += 1
        self._gen_block(stmt.body)
        self.indent_level -= 1
        self._emit("}")

    def _gen_lvalue(self, expr: Expr) -> str:
        if isinstance(expr, IdentifierExpr):
            return expr.name
        if isinstance(expr, ArrayAccessExpr):
            return f"{expr.array_name}[{self._gen_expr(expr.index)}]"
        raise TypeError(f"Invalid assignment target expression: {type(expr)!r}")

    def _gen_expr(self, expr: Expr) -> str:
        if isinstance(expr, IdentifierExpr):
            return expr.name
        if isinstance(expr, NumberExpr):
            return expr.value
        if isinstance(expr, StringExpr):
            return expr.value
        if isinstance(expr, BoolExpr):
            return "true" if expr.value else "false"

        if isinstance(expr, UnaryExpr):
            inner = self._gen_expr(expr.operand)
            if expr.op == "!":
                return f"(!({inner}))"
            return f"({expr.op}{inner})"

        if isinstance(expr, BinaryExpr):
            left = self._gen_expr(expr.left)
            right = self._gen_expr(expr.right)
            return f"({left} {expr.op} {right})"

        if isinstance(expr, FunctionCallExpr):
            parts = ", ".join(self._gen_expr(a) for a in expr.arguments)
            return f"{expr.callee}({parts})"

        if isinstance(expr, ArrayAccessExpr):
            return f"{expr.array_name}[{self._gen_expr(expr.index)}]"

        raise TypeError(f"Unsupported expression node: {type(expr)!r}")


class ExecutionResult:
    """Everything the IDE needs after trying to compile and run one program."""

    def __init__(self) -> None:
        self.lexer_error: Optional[str] = None
        self.parse_error: Optional[str] = None
        self.tokens_text: str = ""
        self.ast_text: str = ""
        self.semantic_errors: list[str] = []
        self.cpp_source: str = ""
        self.stdout_text: str = ""
        self.exec_error: Optional[str] = None


def compile_and_run_gamescript(source: str, *, case_insensitive: bool = False) -> ExecutionResult:
    """
    Full pipeline used by the GUI: tokenize, parse, analyze, generate, compile, execute.

    Lexer/Parser/Semantic stages stay exactly as in the rest of this file;
    this function only wires them together and captures runtime output.
    """
    out = ExecutionResult()
    try:
        lexer = Lexer(case_insensitive=case_insensitive)
        tokens = list(lexer.tokenize(source))
        token_lines = [f"{'Type':<15} | {'Value':<20} | Line:Col", "-" * 60]
        for t in tokens:
            token_lines.append(f"{t.type:<15} | {t.value:<20} | {t.line}:{t.col}")
        out.tokens_text = "\n".join(token_lines)
    except LexerError as e:
        out.lexer_error = str(e)
        return out

    try:
        ast = Parser(tokens).parse_program()
        # Reuse the existing AST formatter exactly (no new AST printer).
        out.ast_text = pretty_ast(ast)
    except ParseError as e:
        out.parse_error = str(e)
        return out

    analyzer = SemanticAnalyzer()
    out.semantic_errors = list(analyzer.analyze(ast))
    if out.semantic_errors:
        gen = CodeGenerator()
        out.cpp_source = gen.generate(ast)
        return out

    gen = CodeGenerator()
    out.cpp_source = gen.generate(ast)

    compiler = shutil.which("g++") or shutil.which("clang++")
    if compiler is None:
        out.exec_error = "No C++ compiler found. Install g++ or clang++ and ensure it is in PATH."
        return out

    with tempfile.TemporaryDirectory(prefix="gamescript_cpp_") as tmp_dir:
        src_path = os.path.join(tmp_dir, "program.cpp")
        exe_name = "program.exe" if os.name == "nt" else "program"
        exe_path = os.path.join(tmp_dir, exe_name)
        with open(src_path, "w", encoding="utf-8") as f:
            f.write(out.cpp_source)

        try:
            compile_proc = subprocess.run(
                [compiler, src_path, "-std=c++17", "-O2", "-o", exe_path],
                capture_output=True,
                text=True,
                timeout=20,
                check=False,
            )
            if compile_proc.returncode != 0:
                out.exec_error = (
                    "C++ compilation failed:\n"
                    + (compile_proc.stderr.strip() or compile_proc.stdout.strip() or "Unknown compiler error.")
                )
                return out

            run_proc = subprocess.run(
                [exe_path],
                input="",
                capture_output=True,
                text=True,
                timeout=10,
                check=False,
            )
            out.stdout_text = run_proc.stdout
            if run_proc.returncode != 0:
                err = run_proc.stderr.strip()
                out.exec_error = f"Program exited with code {run_proc.returncode}" + (f": {err}" if err else "")
        except subprocess.TimeoutExpired:
            out.exec_error = "Program execution timed out."
        except Exception as e:  # noqa: BLE001 — show any runtime error in the IDE
            out.exec_error = f"{type(e).__name__}: {e}"
    return out


# -------------------- Tkinter Mini IDE --------------------

class CompilerIDE:
    """Simple two-pane editor + terminal with a RUN button (uses this file's compiler)."""

    def __init__(self, root: tk.Tk) -> None:
        self.root = root
        self.root.title("GameScript Mini IDE")
        self.root.geometry("1200x700")
        self.root.resizable(True, True)
        self.root.minsize(900, 520)
        self.is_maximized = False

        self.mono = tkfont.Font(family="Consolas", size=11)

        main = tk.PanedWindow(root, orient=tk.HORIZONTAL, sashwidth=6, bg="#1e1e1e")
        main.pack(fill=tk.BOTH, expand=True)

        # Left: editor (dark background, white text)
        editor_frame = tk.Frame(main, bg="#2b2b2b")
        main.add(editor_frame, stretch="always")

        editor_label = tk.Label(
            editor_frame,
            text="GameScript source",
            fg="#cccccc",
            bg="#2b2b2b",
            font=self.mono,
        )
        editor_label.pack(anchor="w", padx=6, pady=(6, 0))

        self.editor = scrolledtext.ScrolledText(
            editor_frame,
            wrap=tk.NONE,
            bg="#2b2b2b",
            fg="#ffffff",
            insertbackground="#ffffff",
            font=self.mono,
            undo=True,
        )
        self.editor.pack(fill=tk.BOTH, expand=True, padx=6, pady=6)

        # Right: terminal (black background, green text)
        term_frame = tk.Frame(main, bg="#000000")
        main.add(term_frame, stretch="always")

        term_label = tk.Label(
            term_frame,
            text="Output (semantic / generated C++ / stdout)",
            fg="#cccccc",
            bg="#000000",
            font=self.mono,
        )
        term_label.pack(anchor="w", padx=6, pady=(6, 0))

        self.terminal = scrolledtext.ScrolledText(
            term_frame,
            wrap=tk.WORD,
            bg="#000000",
            fg="#00ff00",
            insertbackground="#00ff00",
            font=self.mono,
            state=tk.DISABLED,
        )
        self.terminal.pack(fill=tk.BOTH, expand=True, padx=6, pady=6)

        # Bottom bar: RUN
        bottom = tk.Frame(root, bg="#1e1e1e")
        bottom.pack(side=tk.BOTTOM, fill=tk.X)

        self.run_btn = tk.Button(
            bottom,
            text="RUN",
            command=self.on_run_clicked,
            font=self.mono,
            bg="#1e6fff",
            fg="#ffffff",
            activebackground="#1558cc",
            activeforeground="#ffffff",
            relief=tk.FLAT,
            bd=1,
            cursor="hand2",
            padx=14,
            pady=6,
            disabledforeground="#d9e8ff",
        )
        self.run_btn.pack(side=tk.LEFT, padx=8, pady=8)

        self.min_btn = tk.Button(
            bottom,
            text="Minimize",
            command=self._minimize_window,
            font=self.mono,
            bg="#3c3c3c",
            fg="#ffffff",
            activebackground="#555555",
            activeforeground="#ffffff",
        )
        self.min_btn.pack(side=tk.RIGHT, padx=(0, 8), pady=8)

        self.max_btn = tk.Button(
            bottom,
            text="Maximize",
            command=self._toggle_maximize,
            font=self.mono,
            bg="#3c3c3c",
            fg="#ffffff",
            activebackground="#555555",
            activeforeground="#ffffff",
        )
        self.max_btn.pack(side=tk.RIGHT, padx=8, pady=8)

        self.status_label = tk.Label(
            bottom,
            text="Ready",
            fg="#cccccc",
            bg="#1e1e1e",
            font=self.mono,
        )
        self.status_label.pack(side=tk.LEFT, padx=8)

        self._build_context_menus()
        self._bind_clipboard_shortcuts()
        self._seed_sample_editor()

    def _seed_sample_editor(self) -> None:
        sample = (
            "# import engine\n"
            "score start() {\n"
            "    score high = 100;\n"
            "    check (high >= 50) {\n"
            "        display \"Winner\";\n"
            "        high += 20;\n"
            "        display high;\n"
            "    }\n"
            "    end 0;\n"
            "}\n"
        )
        self.editor.insert(tk.END, sample)

    def _build_context_menus(self) -> None:
        self.editor_menu = tk.Menu(self.root, tearoff=0)
        self.editor_menu.add_command(label="Copy", command=lambda: self.editor.event_generate("<<Copy>>"))
        self.editor_menu.add_command(label="Paste", command=lambda: self.editor.event_generate("<<Paste>>"))
        self.editor_menu.add_command(label="Cut", command=lambda: self.editor.event_generate("<<Cut>>"))
        self.editor_menu.add_separator()
        self.editor_menu.add_command(label="Select All", command=lambda: self.editor.tag_add(tk.SEL, "1.0", tk.END))

        self.terminal_menu = tk.Menu(self.root, tearoff=0)
        self.terminal_menu.add_command(label="Copy", command=lambda: self.terminal.event_generate("<<Copy>>"))
        self.terminal_menu.add_separator()
        self.terminal_menu.add_command(label="Select All", command=lambda: self.terminal.tag_add(tk.SEL, "1.0", tk.END))

        self.editor.bind("<Button-3>", lambda e: self._show_context_menu(self.editor_menu, e))
        self.terminal.bind("<Button-3>", lambda e: self._show_context_menu(self.terminal_menu, e))

    def _show_context_menu(self, menu: tk.Menu, event: tk.Event) -> str:
        event.widget.focus_set()
        menu.tk_popup(event.x_root, event.y_root)
        menu.grab_release()
        return "break"

    def _bind_clipboard_shortcuts(self) -> None:
        # Ctrl shortcuts for Windows/Linux
        self.editor.bind("<Control-c>", lambda e: self._copy_from_widget(self.editor))
        self.editor.bind("<Control-v>", lambda e: self._paste_to_widget(self.editor))
        self.editor.bind("<Control-x>", lambda e: self._cut_from_widget(self.editor))
        self.editor.bind("<Control-a>", lambda e: self._select_all_in_widget(self.editor))

        self.terminal.bind("<Control-c>", lambda e: self._copy_from_widget(self.terminal))
        self.terminal.bind("<Control-a>", lambda e: self._select_all_in_widget(self.terminal))

        # Command shortcuts exclusively for macOS (darwin)
        import sys
        if sys.platform == "darwin":
            self.editor.bind("<Command-c>", lambda e: self._copy_from_widget(self.editor))
            self.editor.bind("<Command-v>", lambda e: self._paste_to_widget(self.editor))
            self.editor.bind("<Command-x>", lambda e: self._cut_from_widget(self.editor))
            self.editor.bind("<Command-a>", lambda e: self._select_all_in_widget(self.editor))

            self.terminal.bind("<Command-c>", lambda e: self._copy_from_widget(self.terminal))
            self.terminal.bind("<Command-a>", lambda e: self._select_all_in_widget(self.terminal))

    def _copy_from_widget(self, widget: tk.Text) -> str:
        widget.event_generate("<<Copy>>")
        return "break"

    def _paste_to_widget(self, widget: tk.Text) -> str:
        widget.event_generate("<<Paste>>")
        return "break"

    def _cut_from_widget(self, widget: tk.Text) -> str:
        widget.event_generate("<<Cut>>")
        return "break"

    def _select_all_in_widget(self, widget: tk.Text) -> str:
        widget.tag_add(tk.SEL, "1.0", tk.END)
        widget.mark_set(tk.INSERT, "1.0")
        widget.see(tk.INSERT)
        return "break"

    def _set_terminal_text(self, text: str) -> None:
        self.terminal.config(state=tk.NORMAL)
        self.terminal.delete("1.0", tk.END)
        self.terminal.insert(tk.END, text)
        self.terminal.config(state=tk.DISABLED)

    def _minimize_window(self) -> None:
        self.root.iconify()

    def _toggle_maximize(self) -> None:
        self.is_maximized = not self.is_maximized
        self.root.state("zoomed" if self.is_maximized else "normal")
        self.max_btn.config(text="Restore" if self.is_maximized else "Maximize")

    def _set_running_state(self, running: bool) -> None:
        btn_state = tk.DISABLED if running else tk.NORMAL
        self.run_btn.config(state=btn_state)
        self.min_btn.config(state=tk.NORMAL)
        self.max_btn.config(state=tk.NORMAL)
        self.status_label.config(text="Running..." if running else "Ready")

    def _format_result_text(self, result: ExecutionResult) -> str:
        lines: list[str] = []
        lines.append("========================================")
        lines.append("=== TOKENS ===")
        lines.append("========================================")
        if result.tokens_text:
            lines.append(result.tokens_text)
        else:
            lines.append("(optional lexer tokens not available due to lexer failure)")

        if result.lexer_error:
            lines.append("\n========================================")
            lines.append("=== AST ===")
            lines.append("========================================")
            lines.append("(AST not available due to lexer failure)")
            lines.append("\n========================================")
            lines.append("=== SEMANTIC ANALYSIS ===")
            lines.append("========================================")
            lines.append(f"[Lexer Error]\n{result.lexer_error}")
            lines.append("\n========================================")
            lines.append("=== GENERATED C++ ===")
            lines.append("========================================")
            lines.append("(generated C++ not available)")
            lines.append("\n========================================")
            lines.append("=== PROGRAM OUTPUT ===")
            lines.append("========================================")
            lines.append("(program output not available)")
            return "\n".join(lines)

        if result.parse_error:
            lines.append("\n========================================")
            lines.append("=== AST ===")
            lines.append("========================================")
            lines.append("(AST not available due to parser failure)")
            lines.append("\n========================================")
            lines.append("=== SEMANTIC ANALYSIS ===")
            lines.append("========================================")
            lines.append(f"[Parser Error]\n{result.parse_error}")
            lines.append("\n========================================")
            lines.append("=== GENERATED C++ ===")
            lines.append("========================================")
            lines.append("(generated C++ not available)")
            lines.append("\n========================================")
            lines.append("=== PROGRAM OUTPUT ===")
            lines.append("========================================")
            lines.append("(program output not available)")
            return "\n".join(lines)

        # AST is generated right after parsing and shown before semantic analysis.
        lines.append("\n========================================")
        lines.append("=== AST ===")
        lines.append("========================================")
        lines.append(result.ast_text or "(empty AST)")

        lines.append("\n========================================")
        lines.append("=== SEMANTIC ANALYSIS ===")
        lines.append("========================================")
        if result.semantic_errors:
            lines.append("Semantic errors:")
            lines.extend(f" - {msg}" for msg in result.semantic_errors)
            lines.append(
                "\n(Generated C++ is shown anyway for debugging, but compile/run was skipped.)"
            )
        else:
            lines.append("No semantic errors.")

        lines.append("\n========================================")
        lines.append("=== GENERATED C++ ===")
        lines.append("========================================")
        lines.append(result.cpp_source or "<empty>")

        lines.append("\n========================================")
        lines.append("=== PROGRAM OUTPUT ===")
        lines.append("========================================")
        if result.exec_error:
            lines.append(f"[Runtime Error]\n{result.exec_error}")
        elif result.stdout_text:
            lines.append(result.stdout_text.rstrip("\n"))
        else:
            lines.append("(no output)")

        return "\n".join(lines)

    def _run_pipeline_worker(self, source: str) -> None:
        try:
            result = compile_and_run_gamescript(source, case_insensitive=False)
            text = self._format_result_text(result)
        except Exception as e:  # noqa: BLE001 — surface unexpected worker failures in the IDE
            text = f"[Unexpected Error]\n{type(e).__name__}: {e}"
        self.root.after(0, lambda: self._on_pipeline_complete(text))

    def _on_pipeline_complete(self, output_text: str) -> None:
        self._set_terminal_text(output_text)
        self._set_running_state(False)

    def on_run_clicked(self) -> None:
        """Full compile-and-run pipeline from editor text to terminal output."""
        self._set_running_state(True)
        self._set_terminal_text("Running compile + C++ build...\nPlease wait.")
        source = self.editor.get("1.0", tk.END)
        worker = threading.Thread(
            target=self._run_pipeline_worker,
            args=(source,),
            daemon=True,
        )
        worker.start()


def run_cli_demo() -> None:
    """Original console demo: lexer table, AST print, semantic errors."""
    game_code = r'''
# import engine
score start() {
    score high = 100;
    check (high >= 50) {
        display "Winner";
        high += 20;
        display high;
        // comment
        /* block
           comment */
    }
    end 0;
}
'''

    lx = Lexer(case_insensitive=False)
    print(f"{'Type':<15} | {'Value':<20} | Line:Col")
    print("-" * 60)
    tokens = list(lx.tokenize(game_code))
    for t in tokens:
        print(f"{t.type:<15} | {t.value:<20} | {t.line}:{t.col}")

    print("\n" + "=" * 60)
    print("AST")
    print("=" * 60)
    ast = Parser(tokens).parse_program()
    print(pretty_ast(ast))

    print("\n" + "=" * 60)
    print("Semantic Errors")
    print("=" * 60)
    analyzer = SemanticAnalyzer()
    errors = analyzer.analyze(ast)
    if not errors:
        print("No semantic errors")
    else:
        for e in errors:
            print(e)

    print("\n" + "=" * 60)
    print("Generated C++")
    print("=" * 60)
    cpp = CodeGenerator().generate(ast)
    print(cpp)


def main() -> None:
    """Launch the Tkinter IDE (default when running this file)."""
    root = tk.Tk()
    CompilerIDE(root)
    root.mainloop()


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--demo":
        run_cli_demo()
    else:
        main()