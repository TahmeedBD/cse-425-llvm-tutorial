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

enum class Type { Float, Bool };

enum class ExprKind { Number, Boolean, Variable, Unary, Binary, Call, If };
enum class StatementKind { Return, For, Expression, Declaration, Assignment };

struct Expr {
  ExprKind kind;
  SourceLocation location;
  Expr(ExprKind kind, SourceLocation location)
      : kind(kind), location(location) {}
  virtual ~Expr() = default;
  virtual void print(std::ostream &out, unsigned depth) const = 0;
};

using ExprPtr = std::unique_ptr<Expr>;

struct NumberExpr final : Expr {
  std::string spelling;
  double value;

  explicit NumberExpr(Token token)
      : Expr(ExprKind::Number, token.location),
        spelling(std::move(token.lexeme)), value(token.number) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct BooleanExpr final : Expr {
  bool value;

  BooleanExpr(Token token, bool value)
      : Expr(ExprKind::Boolean, token.location), value(value) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct VariableExpr final : Expr {
  std::string name;

  explicit VariableExpr(Token token)
      : Expr(ExprKind::Variable, token.location),
        name(std::move(token.lexeme)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct UnaryExpr final : Expr {
  std::string op;
  ExprPtr operand;

  UnaryExpr(Token token, ExprPtr operand)
      : Expr(ExprKind::Unary, token.location), op(std::move(token.lexeme)),
        operand(std::move(operand)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct BinaryExpr final : Expr {
  std::string op;
  ExprPtr left;
  ExprPtr right;

  BinaryExpr(Token token, ExprPtr left, ExprPtr right)
      : Expr(ExprKind::Binary, token.location), op(std::move(token.lexeme)),
        left(std::move(left)), right(std::move(right)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct CallExpr final : Expr {
  std::string callee;
  std::vector<ExprPtr> arguments;

  CallExpr(Token token, std::vector<ExprPtr> arguments)
      : Expr(ExprKind::Call, token.location), callee(std::move(token.lexeme)),
        arguments(std::move(arguments)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct IfExpr final : Expr {
  ExprPtr condition;
  ExprPtr thenValue;
  ExprPtr elseValue;

  IfExpr(SourceLocation location, ExprPtr condition, ExprPtr thenValue,
         ExprPtr elseValue)
      : Expr(ExprKind::If, location), condition(std::move(condition)),
        thenValue(std::move(thenValue)), elseValue(std::move(elseValue)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct Statement {
  StatementKind kind;
  SourceLocation location;
  Statement(StatementKind kind, SourceLocation location)
      : kind(kind), location(location) {}
  virtual ~Statement() = default;
  virtual void print(std::ostream &out, unsigned depth) const = 0;
};

struct ReturnStmt final : Statement {
  ExprPtr value;

  ReturnStmt(SourceLocation location, ExprPtr value)
      : Statement(StatementKind::Return, location), value(std::move(value)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct ExpressionStmt final : Statement {
  ExprPtr value;

  explicit ExpressionStmt(ExprPtr value)
      : Statement(StatementKind::Expression, value->location),
        value(std::move(value)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct DeclarationStmt final : Statement {
  std::string name;
  Type type;
  bool isMutable;
  ExprPtr initializer;

  DeclarationStmt(Token name, Type type, bool isMutable, ExprPtr initializer)
      : Statement(StatementKind::Declaration, name.location),
        name(std::move(name.lexeme)), type(type), isMutable(isMutable),
        initializer(std::move(initializer)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct AssignmentStmt final : Statement {
  std::string name;
  ExprPtr value;

  AssignmentStmt(Token name, ExprPtr value)
      : Statement(StatementKind::Assignment, name.location),
        name(std::move(name.lexeme)), value(std::move(value)) {}
  void print(std::ostream &out, unsigned depth) const override;
};

struct Block {
  SourceLocation location;
  std::vector<std::unique_ptr<Statement>> statements;
  void print(std::ostream &out, unsigned depth) const;
};

struct ForStmt final : Statement {
  std::string counter;
  Type counterType;
  ExprPtr initial;
  ExprPtr condition;
  ExprPtr step;
  Block body;

  ForStmt(SourceLocation location, std::string counter, Type counterType,
          ExprPtr initial, ExprPtr condition, ExprPtr step, Block body)
      : Statement(StatementKind::For, location), counter(std::move(counter)),
        counterType(counterType), initial(std::move(initial)),
        condition(std::move(condition)), step(std::move(step)),
        body(std::move(body)) {}
  void print(std::ostream &out, unsigned depth) const override;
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
