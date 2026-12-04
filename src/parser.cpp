#include "parser.h"

namespace toy {
namespace {

constexpr int OrPrecedence = 2;
constexpr int AndPrecedence = 4;
constexpr int NotPrecedence = 6;
constexpr int ComparisonPrecedence = 10;

int precedence(const Token &token) {
  if (token.kind == TokenKind::Or)
    return OrPrecedence;
  if (token.kind == TokenKind::And)
    return AndPrecedence;
  if (token.kind != TokenKind::Symbol)
    return -1;
  const auto &op = token.lexeme;
  if (op == "*" || op == "/")
    return 30;
  if (op == "+" || op == "-")
    return 20;
  if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" ||
      op == ">=")
    return ComparisonPrecedence;
  return -1;
}

} // namespace

Parser::Parser(std::string source)
    : lexer_(std::move(source)), current_(lexer_.next()), next_(lexer_.next()) {
  checkToken();
}

void Parser::checkToken() const {
  if (current_.kind == TokenKind::Error)
    fail(current_.diagnostic);
}

void Parser::fail(const std::string &message) const {
  throw ParseError(current_.location, message);
}

Token Parser::consume() {
  Token token = std::move(current_);
  current_ = std::move(next_);
  checkToken();
  next_ = lexer_.next();
  return token;
}

Token Parser::expect(TokenKind kind, const char *message) {
  if (current_.kind != kind)
    fail(message);
  return consume();
}

bool Parser::isSymbol(const char *symbol) const {
  return current_.kind == TokenKind::Symbol && current_.lexeme == symbol;
}

Token Parser::expectSymbol(const char *symbol) {
  if (!isSymbol(symbol))
    fail(std::string("expected '") + symbol + "'");
  return consume();
}

Program Parser::parse() {
  Program program;
  while (current_.kind != TokenKind::Eof) {
    if (current_.kind == TokenKind::Function) {
      program.items.emplace_back(parseFunction());
    } else {
      program.items.emplace_back(parseLineExpression());
    }
  }
  return program;
}

Function Parser::parseFunction() {
  auto signature = parseSignature();
  expectSymbol(":");
  expect(TokenKind::Newline, "expected newline after function signature");
  auto body = parseBlock();
  return {std::move(signature), std::move(body)};
}

Signature Parser::parseSignature() {
  const auto keyword = expect(TokenKind::Function, "expected 'function'");
  auto name = expect(TokenKind::Identifier, "expected function name");
  expectSymbol("(");
  std::vector<Parameter> parameters;
  if (!isSymbol(")")) {
    do {
      parameters.push_back(parseParameter());
      if (!isSymbol(","))
        break;
      consume();
    } while (true);
  }
  expectSymbol(")");
  expectSymbol("->");
  const auto returnType = parseType();
  return {keyword.location, std::move(name.lexeme), std::move(parameters),
          returnType};
}

Parameter Parser::parseParameter() {
  auto name = expect(TokenKind::Identifier, "expected parameter name");
  expectSymbol(":");
  const auto type = parseType();
  return {name.location, std::move(name.lexeme), type};
}

Type Parser::parseType() {
  if (current_.kind == TokenKind::Float) {
    consume();
    return Type::Float;
  }
  if (current_.kind == TokenKind::Bool) {
    consume();
    return Type::Bool;
  }
  fail("expected supported type 'float' or 'bool'");
}

Block Parser::parseBlock() {
  const auto indent = expect(TokenKind::Indent, "expected indented body");
  Block block{indent.location, {}};
  while (auto statement = parseStatement())
    block.statements.push_back(std::move(statement));

  const auto keyword =
      expect(TokenKind::Return, "expected explicit 'return' statement");
  auto value = parseLineExpression("expected end of return statement");
  block.statements.push_back(
      std::make_unique<ReturnStmt>(keyword.location, std::move(value)));
  expect(TokenKind::Dedent, "expected end of function body (one return only)");
  return block;
}

std::unique_ptr<Statement> Parser::parseStatement() {
  if (current_.kind == TokenKind::For)
    return parseFor();
  if (current_.kind == TokenKind::Let) {
    consume();
    return parseDeclaration(false);
  }
  if (current_.kind == TokenKind::Identifier &&
      next_.kind == TokenKind::Symbol) {
    if (next_.lexeme == ":")
      return parseDeclaration(true);
    if (next_.lexeme == "=")
      return parseAssignment();
  }
  return nullptr;
}

std::unique_ptr<DeclarationStmt> Parser::parseDeclaration(bool isMutable) {
  auto name = expect(TokenKind::Identifier, "expected local name");
  expectSymbol(":");
  const Type type = parseType();
  expectSymbol("=");
  auto initializer = parseLineExpression("expected end of declaration");
  return std::make_unique<DeclarationStmt>(std::move(name), type, isMutable,
                                           std::move(initializer));
}

std::unique_ptr<AssignmentStmt> Parser::parseAssignment() {
  auto name = consume();
  expectSymbol("=");
  auto value = parseLineExpression("expected end of assignment");
  return std::make_unique<AssignmentStmt>(std::move(name), std::move(value));
}

std::unique_ptr<ForStmt> Parser::parseFor() {
  const auto keyword = expect(TokenKind::For, "expected 'for'");
  auto counter = expect(TokenKind::Identifier, "expected loop counter name");
  expectSymbol(":");
  const Type type = parseType();
  expectSymbol("=");
  auto initial = parseExpression();
  expectSymbol(",");
  auto condition = parseExpression();
  ExprPtr step;
  if (isSymbol(",")) {
    consume();
    step = parseExpression();
  }
  expectSymbol(":");
  expect(TokenKind::Newline, "expected newline after for header");
  const auto indent = expect(TokenKind::Indent, "expected indented loop body");
  Block body{indent.location, {}};
  do {
    if (auto statement = parseStatement())
      body.statements.push_back(std::move(statement));
    else
      body.statements.push_back(
          std::make_unique<ExpressionStmt>(parseLineExpression()));
  } while (current_.kind != TokenKind::Dedent);
  consume();
  return std::make_unique<ForStmt>(
      keyword.location, std::move(counter.lexeme), type, std::move(initial),
      std::move(condition), std::move(step), std::move(body));
}

ExprPtr Parser::parseLineExpression(const char *endMessage) {
  // An indented expression consumes its final newline inside the last branch.
  if (current_.kind == TokenKind::If)
    return parseIf();
  auto expression = parseExpression();
  expect(TokenKind::Newline, endMessage);
  return expression;
}

ExprPtr Parser::parseIf() {
  const auto keyword = expect(TokenKind::If, "expected 'if'");
  auto condition = parseExpression();
  auto thenValue = parseBranch();
  expect(TokenKind::Else, "expected 'else' branch for if expression");
  auto elseValue = parseBranch();
  return std::make_unique<IfExpr>(keyword.location, std::move(condition),
                                  std::move(thenValue), std::move(elseValue));
}

ExprPtr Parser::parseBranch() {
  expectSymbol(":");
  expect(TokenKind::Newline, "expected newline before conditional branch");
  expect(TokenKind::Indent, "expected indented conditional branch");
  auto value = parseLineExpression();
  expect(TokenKind::Dedent, "expected end of conditional branch");
  return value;
}

// Precedence climbing: the right operand accepts only tighter operators,
// which makes arithmetic and logical binary operators left-associative.
ExprPtr Parser::parseExpression(int minPrecedence) {
  ExprPtr left;
  if (minPrecedence <= NotPrecedence && current_.kind == TokenKind::Not) {
    auto op = consume();
    left = std::make_unique<UnaryExpr>(std::move(op),
                                       parseExpression(NotPrecedence));
  } else {
    left = parseUnary();
  }

  bool compared = false;
  while (precedence(current_) >= minPrecedence) {
    const int priority = precedence(current_);
    if (priority == ComparisonPrecedence) {
      if (compared)
        fail("comparison operators cannot be chained; use parentheses");
      compared = true;
    }
    auto op = consume();
    auto right = parseExpression(priority + 1);
    left = std::make_unique<BinaryExpr>(std::move(op), std::move(left),
                                        std::move(right));
  }
  return left;
}

ExprPtr Parser::parseUnary() {
  if (isSymbol("-")) {
    auto op = consume();
    return std::make_unique<UnaryExpr>(std::move(op), parseUnary());
  }
  return parsePrimary();
}

ExprPtr Parser::parsePrimary() {
  if (current_.kind == TokenKind::Number)
    return std::make_unique<NumberExpr>(consume());
  if (current_.kind == TokenKind::True)
    return std::make_unique<BooleanExpr>(consume(), true);
  if (current_.kind == TokenKind::False)
    return std::make_unique<BooleanExpr>(consume(), false);
  if (current_.kind == TokenKind::Identifier)
    return parseIdentifier();
  if (isSymbol("(")) {
    consume();
    auto expression = parseExpression();
    expectSymbol(")");
    return expression;
  }
  fail("expected expression");
}

ExprPtr Parser::parseIdentifier() {
  auto name = consume();
  if (!isSymbol("("))
    return std::make_unique<VariableExpr>(std::move(name));
  consume();
  std::vector<ExprPtr> arguments;
  if (!isSymbol(")")) {
    do {
      arguments.push_back(parseExpression());
      if (!isSymbol(","))
        break;
      consume();
    } while (true);
  }
  expectSymbol(")");
  return std::make_unique<CallExpr>(std::move(name), std::move(arguments));
}

} // namespace toy
