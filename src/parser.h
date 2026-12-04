#ifndef TOY_PARSER_H
#define TOY_PARSER_H

#include "ast.h"

#include <stdexcept>

namespace toy {

class ParseError : public std::runtime_error {
public:
  SourceLocation location;

  ParseError(SourceLocation location, const std::string &message)
      : std::runtime_error(message), location(location) {}
};

class Parser {
public:
  explicit Parser(std::string source);
  Program parse();

private:
  Token consume();
  Token expect(TokenKind kind, const char *message);
  Token expectSymbol(const char *symbol);
  bool isSymbol(const char *symbol) const;
  void checkToken() const;
  [[noreturn]] void fail(const std::string &message) const;

  Function parseFunction();
  Signature parseSignature();
  Parameter parseParameter();
  Type parseType();
  Block parseBlock();
  ExprPtr parseExpression(int minPrecedence = 0);
  ExprPtr parseUnary();
  ExprPtr parsePrimary();
  ExprPtr parseIdentifier();

  Lexer lexer_;
  Token current_;
};

} // namespace toy

#endif
