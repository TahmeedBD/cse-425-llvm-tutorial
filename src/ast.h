#ifndef TOY_AST_H
#define TOY_AST_H

#include "lexer.h"

#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace toy {

enum class Type { Float };

struct Expr {
  SourceLocation location;
  explicit Expr(SourceLocation location) : location(location) {}
  virtual ~Expr() = default;
  virtual void print(std::ostream &out, unsigned depth) const = 0;
};

using ExprPtr = std::unique_ptr<Expr>;

struct NumberExpr final : Expr {
  std::string spelling;
  double value;

  explicit NumberExpr(Token token)
      : Expr(token.location), spelling(std::move(token.lexeme)),
        value(token.number) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct VariableExpr final : Expr {
  std::string name;

  explicit VariableExpr(Token token)
      : Expr(token.location), name(std::move(token.lexeme)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct UnaryExpr final : Expr {
  std::string op;
  ExprPtr operand;

  UnaryExpr(Token token, ExprPtr operand)
      : Expr(token.location), op(std::move(token.lexeme)),
        operand(std::move(operand)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct BinaryExpr final : Expr {
  std::string op;
  ExprPtr left;
  ExprPtr right;

  BinaryExpr(Token token, ExprPtr left, ExprPtr right)
      : Expr(token.location), op(std::move(token.lexeme)),
        left(std::move(left)), right(std::move(right)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct CallExpr final : Expr {
  std::string callee;
  std::vector<ExprPtr> arguments;

  CallExpr(Token token, std::vector<ExprPtr> arguments)
      : Expr(token.location), callee(std::move(token.lexeme)),
        arguments(std::move(arguments)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct Statement {
  SourceLocation location;
  explicit Statement(SourceLocation location) : location(location) {}
  virtual ~Statement() = default;
  virtual void print(std::ostream &out, unsigned depth) const = 0;
};

struct ReturnStmt final : Statement {
  ExprPtr value;

  ReturnStmt(SourceLocation location, ExprPtr value)
      : Statement(location), value(std::move(value)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct Block {
  SourceLocation location;
  std::vector<std::unique_ptr<Statement>> statements;
  void print(std::ostream &out, unsigned depth) const;
};

struct Parameter {
  SourceLocation location;
  std::string name;
  Type type;
};

struct Signature {
  SourceLocation location;
  std::string name;
  std::vector<Parameter> parameters;
  Type returnType;
};

struct Function {
  Signature signature;
  Block body;
  void print(std::ostream &out, unsigned depth) const;
};

// A standalone expression is a tutorial development facility, not a function.
using TopLevel = std::variant<Function, ExprPtr>;

struct Program {
  std::vector<TopLevel> items;
  void print(std::ostream &out) const;
};

} // namespace toy

#endif
