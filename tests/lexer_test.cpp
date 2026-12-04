#include "../src/lexer.h"

#include <cstdlib>
#include <iostream>
#include <string>

using toy::Lexer;
using toy::TokenKind;

namespace {

void require(bool condition, const char *message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
  }
}

void expect(Lexer &lexer, TokenKind kind, const std::string &lexeme) {
  const auto token = lexer.next();
  require(token.kind == kind && token.lexeme == lexeme, "token mismatch");
}

void expectNumber(const char *source, double value) {
  Lexer lexer(source);
  const auto token = lexer.next();
  require(token.kind == TokenKind::Number && token.number == value &&
              token.lexeme == source,
          "valid numeric literal");
  expect(lexer, TokenKind::Newline, "");
  expect(lexer, TokenKind::Eof, "");
}

void expectError(const char *source) {
  Lexer lexer(source);
  const auto token = lexer.next();
  require(token.kind == TokenKind::Error && !token.diagnostic.empty(),
          "expected lexical diagnostic");
  auto end = lexer.next();
  if (end.kind == TokenKind::Newline)
    end = lexer.next();
  require(end.kind == TokenKind::Eof, "expected EOF after error");
}

} // namespace

int main() {
  Lexer a("function square(x) return x*x;"), b("extern _id2 fn func");
  expect(a, TokenKind::Function, "function");
  expect(b, TokenKind::Identifier, "extern");
  expect(a, TokenKind::Identifier, "square");
  expect(b, TokenKind::Identifier, "_id2");
  expect(b, TokenKind::Identifier, "fn");
  expect(b, TokenKind::Identifier, "func");
  expect(b, TokenKind::Newline, "");
  expect(b, TokenKind::Eof, "");
  expect(a, TokenKind::Symbol, "(");
  expect(a, TokenKind::Identifier, "x");
  expect(a, TokenKind::Symbol, ")");
  expect(a, TokenKind::Return, "return");
  expect(a, TokenKind::Identifier, "x");
  expect(a, TokenKind::Symbol, "*");
  expect(a, TokenKind::Identifier, "x");
  expect(a, TokenKind::Symbol, ";");
  expect(a, TokenKind::Newline, "");
  expect(a, TokenKind::Eof, "");
  expect(a, TokenKind::Eof, "");

  expectNumber("0", 0.0);
  expectNumber("42", 42.0);
  expectNumber(".5", 0.5);
  expectNumber("3.25", 3.25);
  expectNumber("1e3", 1000.0);
  expectNumber("2.5E-3", 0.0025);
  expectError("1.23.45.67");
  expectError("1..2");
  expectError("1e+");
  expectError("1e");
  expectError("1e999");
  expectError("1e-999");
  expectError("1abc");
  expectError("/* unfinished");
  expectError("\x01");

  Lexer booleans("float bool true false");
  expect(booleans, TokenKind::Float, "float");
  expect(booleans, TokenKind::Bool, "bool");
  expect(booleans, TokenKind::True, "true");
  expect(booleans, TokenKind::False, "false");
  expect(booleans, TokenKind::Newline, "");
  expect(booleans, TokenKind::Eof, "");

  Lexer control("if else for iffy elsewhere format");
  expect(control, TokenKind::If, "if");
  expect(control, TokenKind::Else, "else");
  expect(control, TokenKind::For, "for");
  for (const char *name : {"iffy", "elsewhere", "format"})
    expect(control, TokenKind::Identifier, name);
  expect(control, TokenKind::Newline, "");
  expect(control, TokenKind::Eof, "");

  Lexer logical("not and or notice android order");
  expect(logical, TokenKind::Not, "not");
  expect(logical, TokenKind::And, "and");
  expect(logical, TokenKind::Or, "or");
  for (const char *name : {"notice", "android", "order"})
    expect(logical, TokenKind::Identifier, name);
  expect(logical, TokenKind::Newline, "");
  expect(logical, TokenKind::Eof, "");

  Lexer locals("let letter: bool = true");
  expect(locals, TokenKind::Let, "let");
  expect(locals, TokenKind::Identifier, "letter");
  expect(locals, TokenKind::Symbol, ":");
  expect(locals, TokenKind::Bool, "bool");
  expect(locals, TokenKind::Symbol, "=");
  expect(locals, TokenKind::True, "true");
  expect(locals, TokenKind::Newline, "");
  expect(locals, TokenKind::Eof, "");

  Lexer dot("point.x 1.foo . -2");
  expect(dot, TokenKind::Identifier, "point");
  expect(dot, TokenKind::Symbol, ".");
  expect(dot, TokenKind::Identifier, "x");
  expect(dot, TokenKind::Number, "1");
  expect(dot, TokenKind::Symbol, ".");
  expect(dot, TokenKind::Identifier, "foo");
  expect(dot, TokenKind::Symbol, ".");
  expect(dot, TokenKind::Symbol, "-");
  expect(dot, TokenKind::Number, "2");
  expect(dot, TokenKind::Newline, "");
  expect(dot, TokenKind::Eof, "");

  Lexer comments("// first\r\n/* x\n y */function / // last");
  const auto keyword = comments.next();
  require(keyword.kind == TokenKind::Function && keyword.location.line == 3 &&
              keyword.location.column == 6,
          "comment skipping and source positions");
  expect(comments, TokenKind::Symbol, "/");
  expect(comments, TokenKind::Newline, "");
  expect(comments, TokenKind::Eof, "");

  Lexer layout("function f():\r\n"
               "    // ignored\n"
               "\n"
               "    return (\n"
               "  1 +\n"
               "\t2)\n"
               "3");
  expect(layout, TokenKind::Function, "function");
  expect(layout, TokenKind::Identifier, "f");
  expect(layout, TokenKind::Symbol, "(");
  expect(layout, TokenKind::Symbol, ")");
  expect(layout, TokenKind::Symbol, ":");
  expect(layout, TokenKind::Newline, "\r\n");
  expect(layout, TokenKind::Indent, "");
  expect(layout, TokenKind::Return, "return");
  expect(layout, TokenKind::Symbol, "(");
  expect(layout, TokenKind::Number, "1");
  expect(layout, TokenKind::Symbol, "+");
  expect(layout, TokenKind::Number, "2");
  expect(layout, TokenKind::Symbol, ")");
  expect(layout, TokenKind::Newline, "\n");
  expect(layout, TokenKind::Dedent, "");
  expect(layout, TokenKind::Number, "3");
  expect(layout, TokenKind::Newline, "");
  expect(layout, TokenKind::Eof, "");

  Lexer nested("a\n    b\n        c");
  expect(nested, TokenKind::Identifier, "a");
  expect(nested, TokenKind::Newline, "\n");
  expect(nested, TokenKind::Indent, "");
  expect(nested, TokenKind::Identifier, "b");
  expect(nested, TokenKind::Newline, "\n");
  expect(nested, TokenKind::Indent, "");
  expect(nested, TokenKind::Identifier, "c");
  expect(nested, TokenKind::Newline, "");
  expect(nested, TokenKind::Dedent, "");
  expect(nested, TokenKind::Dedent, "");
  expect(nested, TokenKind::Eof, "");

  for (const char *source : {"  x", "\tx", "        x", "a\n    b\n  c"}) {
    Lexer bad(source);
    auto token = bad.next();
    while (token.kind != TokenKind::Error && token.kind != TokenKind::Eof)
      token = bad.next();
    require(token.kind == TokenKind::Error, "invalid indentation");
  }

  Lexer operators("-> == != <= >= - >");
  for (const char *op : {"->", "==", "!=", "<=", ">=", "-", ">"})
    expect(operators, TokenKind::Symbol, op);
  expect(operators, TokenKind::Newline, "");
  expect(operators, TokenKind::Eof, "");

  Lexer block("a /* comment\n continued */b\n");
  expect(block, TokenKind::Identifier, "a");
  expect(block, TokenKind::Newline, "\n");
  expect(block, TokenKind::Identifier, "b");
  expect(block, TokenKind::Newline, "\n");
  expect(block, TokenKind::Eof, "");

  std::cout << "All lexer tests passed.\n";
}
