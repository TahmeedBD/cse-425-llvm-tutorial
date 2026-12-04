#ifndef TOY_LEXER_H
#define TOY_LEXER_H

#include <cstddef>
#include <deque>
#include <string>
#include <vector>

namespace toy {

enum class TokenKind {
  Eof,
  Function,
  Return,
  If,
  Else,
  For,
  Let,
  Float,
  Bool,
  True,
  False,
  Not,
  And,
  Or,
  Identifier,
  Number,
  Symbol,
  Newline,
  Indent,
  Dedent,
  Error
};

struct SourceLocation {
  std::size_t offset = 0;
  std::size_t line = 1;
  std::size_t column = 1;
};

struct Token {
  TokenKind kind;
  std::string lexeme;
  SourceLocation location;
  double number = 0.0;    // Meaningful only for Number.
  std::string diagnostic; // Meaningful only for Error.
};

const char *tokenName(TokenKind kind);

class Lexer {
public:
  explicit Lexer(std::string source);
  Token next();

private:
  bool atEnd() const;
  char peek(std::size_t lookahead = 0) const;
  char advance();
  Token make(TokenKind kind, SourceLocation start) const;
  Token error(SourceLocation start, const char *message) const;
  Token number();
  void newline();
  Token applyIndentation();
  Token takePending();

  std::string source_;
  SourceLocation cursor_;
  std::vector<std::size_t> indents_{0};
  std::deque<Token> pending_;
  std::size_t indentation_ = 0;
  std::size_t parenDepth_ = 0;
  bool lineStart_ = true;
  bool lineHasToken_ = false;
  bool invalidIndent_ = false;
};

} // namespace toy

#endif
