#include "lexer.h"

#include <charconv>
#include <system_error>
#include <utility>

namespace toy {
namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }

bool isIdentifierStart(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool isIdentifierPart(char c) { return isIdentifierStart(c) || isDigit(c); }

bool isHorizontalSpace(char c) {
  return c == ' ' || c == '\t' || c == '\f' || c == '\v';
}

bool isNewline(char c) { return c == '\r' || c == '\n'; }

} // namespace

const char *tokenName(TokenKind kind) {
  switch (kind) {
  case TokenKind::Eof:
    return "EOF";
  case TokenKind::Function:
    return "FUNCTION";
  case TokenKind::Return:
    return "RETURN";
  case TokenKind::If:
    return "IF";
  case TokenKind::Else:
    return "ELSE";
  case TokenKind::For:
    return "FOR";
  case TokenKind::Let:
    return "LET";
  case TokenKind::Float:
    return "FLOAT";
  case TokenKind::Bool:
    return "BOOL";
  case TokenKind::True:
    return "TRUE";
  case TokenKind::False:
    return "FALSE";
  case TokenKind::Not:
    return "NOT";
  case TokenKind::And:
    return "AND";
  case TokenKind::Or:
    return "OR";
  case TokenKind::Identifier:
    return "IDENTIFIER";
  case TokenKind::Number:
    return "NUMBER";
  case TokenKind::Symbol:
    return "SYMBOL";
  case TokenKind::Newline:
    return "NEWLINE";
  case TokenKind::Indent:
    return "INDENT";
  case TokenKind::Dedent:
    return "DEDENT";
  case TokenKind::Error:
    return "ERROR";
  }
  return "UNKNOWN";
}

Lexer::Lexer(std::string source) : source_(std::move(source)) {}

bool Lexer::atEnd() const { return cursor_.offset == source_.size(); }

char Lexer::peek(std::size_t lookahead) const {
  if (lookahead >= source_.size() - cursor_.offset)
    return '\0';
  return source_[cursor_.offset + lookahead];
}

char Lexer::advance() {
  const char c = source_[cursor_.offset++];
  if (c == '\r' || c == '\n') {
    if (c != '\n' || cursor_.offset < 2 || source_[cursor_.offset - 2] != '\r')
      ++cursor_.line;
    cursor_.column = 1;
  } else {
    ++cursor_.column;
  }
  return c;
}

Token Lexer::make(TokenKind kind, SourceLocation start) const {
  return {kind,
          source_.substr(start.offset, cursor_.offset - start.offset),
          start,
          0.0,
          {}};
}

Token Lexer::error(SourceLocation start, const char *message) const {
  Token token = make(TokenKind::Error, start);
  token.diagnostic = message;
  return token;
}

Token Lexer::number() {
  const auto start = cursor_;
  while (isDigit(peek()))
    advance();
  if (peek() == '.' && isDigit(peek(1))) {
    advance();
    while (isDigit(peek()))
      advance();
  }
  if (peek() == 'e' || peek() == 'E') {
    advance();
    if (peek() == '+' || peek() == '-')
      advance();
    if (!isDigit(peek()))
      return error(start, "expected digits in numeric exponent");
    while (isDigit(peek()))
      advance();
  }
  if ((peek() == '.' && (isDigit(peek(1)) || peek(1) == '.')) ||
      isIdentifierStart(peek())) {
    do {
      advance();
    } while (isIdentifierPart(peek()) || peek() == '.');
    return error(start, "malformed numeric literal");
  }

  Token token = make(TokenKind::Number, start);
  const char *begin = token.lexeme.data();
  const char *end = begin + token.lexeme.size();
  const auto result = std::from_chars(begin, end, token.number);
  if (result.ec == std::errc::result_out_of_range)
    return error(start, "numeric literal out of range for double");
  if (result.ec != std::errc{} || result.ptr != end)
    return error(start, "malformed numeric literal");
  return token;
}

// Consume one physical line ending. Only an outer, nonempty logical line
// produces a NEWLINE token.
void Lexer::newline() {
  const auto start = cursor_;
  if (advance() == '\r' && peek() == '\n')
    advance();
  if (parenDepth_ == 0 && lineHasToken_) {
    pending_.push_back(make(TokenKind::Newline, start));
    lineHasToken_ = false;
  }
  lineStart_ = true;
  indentation_ = 0;
  invalidIndent_ = false;
}

Token Lexer::takePending() {
  Token token = std::move(pending_.front());
  pending_.pop_front();
  return token;
}

Token Lexer::applyIndentation() {
  lineStart_ = false;
  const auto start = cursor_;
  if (invalidIndent_ || indentation_ % 4 != 0)
    return error(start, "indentation must use multiples of four spaces");
  if (indentation_ > indents_.back()) {
    if (indentation_ != indents_.back() + 4)
      return error(start, "indentation must increase by four spaces");
    indents_.push_back(indentation_);
    pending_.push_back(make(TokenKind::Indent, start));
  } else {
    while (indentation_ < indents_.back()) {
      indents_.pop_back();
      pending_.push_back(make(TokenKind::Dedent, start));
    }
    if (indentation_ != indents_.back())
      return error(start, "dedent does not match an indentation level");
  }
  // The caller only uses this sentinel when no layout token is pending.
  return make(TokenKind::Eof, start);
}

Token Lexer::next() {
  if (!pending_.empty())
    return takePending();

  // Comments are layout-transparent except for physical line endings.
  // Leading spaces outside comments determine indentation.
  for (;;) {
    if (atEnd()) {
      if (lineHasToken_ && parenDepth_ == 0) {
        lineHasToken_ = false;
        return make(TokenKind::Newline, cursor_);
      }
      if (indents_.size() > 1) {
        indents_.pop_back();
        return make(TokenKind::Dedent, cursor_);
      }
      return make(TokenKind::Eof, cursor_);
    }
    if (isHorizontalSpace(peek())) {
      const char c = advance();
      if (lineStart_ && parenDepth_ == 0) {
        if (c == ' ')
          ++indentation_;
        else
          invalidIndent_ = true;
      }
      continue;
    }
    if (isNewline(peek())) {
      newline();
      if (!pending_.empty())
        return takePending();
      continue;
    }

    const auto start = cursor_;
    if (peek() == '/' && peek(1) == '/') {
      while (!atEnd() && !isNewline(peek()))
        advance();
    } else if (peek() == '/' && peek(1) == '*') {
      advance();
      advance();
      while (!atEnd() && !(peek() == '*' && peek(1) == '/')) {
        if (isNewline(peek()))
          newline();
        else
          advance();
      }
      if (atEnd())
        return error(start, "unterminated block comment");
      advance();
      advance();
      if (!pending_.empty())
        return takePending();
    } else {
      break;
    }
  }

  if (lineStart_ && parenDepth_ == 0) {
    const auto layout = applyIndentation();
    if (layout.kind == TokenKind::Error)
      return layout;
    if (!pending_.empty())
      return takePending();
  }
  lineStart_ = false;
  lineHasToken_ = true;

  const auto start = cursor_;
  if (isIdentifierStart(peek())) {
    do {
      advance();
    } while (isIdentifierPart(peek()));
    Token token = make(TokenKind::Identifier, start);
    if (token.lexeme == "function")
      token.kind = TokenKind::Function;
    else if (token.lexeme == "return")
      token.kind = TokenKind::Return;
    else if (token.lexeme == "if")
      token.kind = TokenKind::If;
    else if (token.lexeme == "else")
      token.kind = TokenKind::Else;
    else if (token.lexeme == "for")
      token.kind = TokenKind::For;
    else if (token.lexeme == "let")
      token.kind = TokenKind::Let;
    else if (token.lexeme == "float")
      token.kind = TokenKind::Float;
    else if (token.lexeme == "bool")
      token.kind = TokenKind::Bool;
    else if (token.lexeme == "true")
      token.kind = TokenKind::True;
    else if (token.lexeme == "false")
      token.kind = TokenKind::False;
    else if (token.lexeme == "not")
      token.kind = TokenKind::Not;
    else if (token.lexeme == "and")
      token.kind = TokenKind::And;
    else if (token.lexeme == "or")
      token.kind = TokenKind::Or;
    return token;
  }
  if (isDigit(peek()) || (peek() == '.' && isDigit(peek(1))))
    return number();

  const char c = advance();
  if (c < 33 || c > 126)
    return error(start, "unsupported source character");
  if ((c == '-' && peek() == '>') ||
      ((c == '=' || c == '!' || c == '<' || c == '>') && peek() == '='))
    advance();
  if (c == '(')
    ++parenDepth_;
  else if (c == ')' && parenDepth_ > 0)
    --parenDepth_;
  return make(TokenKind::Symbol, start);
}

} // namespace toy
