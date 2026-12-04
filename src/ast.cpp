#include "ast.h"

namespace toy {
namespace {

std::ostream &indent(std::ostream &out, unsigned depth) {
  return out << std::string(depth * 2, ' ');
}

const char *typeName(Type type) {
  switch (type) {
  case Type::Float:
    return "float";
  case Type::Bool:
    return "bool";
  }
  return "unknown";
}

} // namespace

void NumberExpr::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "Number " << spelling << '\n';
}

void BooleanExpr::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "Boolean " << (value ? "true" : "false") << '\n';
}

void VariableExpr::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "Variable " << name << '\n';
}

void UnaryExpr::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "Unary " << op << '\n';
  operand->print(out, depth + 1);
}

void BinaryExpr::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "Binary " << op << '\n';
  left->print(out, depth + 1);
  right->print(out, depth + 1);
}

void CallExpr::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "Call " << callee << '\n';
  for (const auto &argument : arguments)
    argument->print(out, depth + 1);
}

void IfExpr::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "If\n";
  indent(out, depth + 1) << "Condition\n";
  condition->print(out, depth + 2);
  indent(out, depth + 1) << "Then\n";
  thenValue->print(out, depth + 2);
  indent(out, depth + 1) << "Else\n";
  elseValue->print(out, depth + 2);
}

void ReturnStmt::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "Return\n";
  value->print(out, depth + 1);
}

void ExpressionStmt::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "ExpressionStatement\n";
  value->print(out, depth + 1);
}

void DeclarationStmt::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << (isMutable ? "Mutable " : "Let ") << name << ": "
                     << typeName(type) << '\n';
  initializer->print(out, depth + 1);
}

void AssignmentStmt::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "Assign " << name << '\n';
  value->print(out, depth + 1);
}

void Block::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "Block\n";
  for (const auto &statement : statements)
    statement->print(out, depth + 1);
}

void ForStmt::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "For " << counter << ": " << typeName(counterType)
                     << '\n';
  indent(out, depth + 1) << "Initial\n";
  initial->print(out, depth + 2);
  indent(out, depth + 1) << "Condition\n";
  condition->print(out, depth + 2);
  if (step) {
    indent(out, depth + 1) << "Step\n";
    step->print(out, depth + 2);
  }
  body.print(out, depth + 1);
}

void Function::print(std::ostream &out, unsigned depth) const {
  indent(out, depth) << "Function " << signature.name << '\n';
  for (const auto &parameter : signature.parameters)
    indent(out, depth + 1) << "Parameter " << parameter.name << ": "
                           << typeName(parameter.type) << '\n';
  indent(out, depth + 1) << "Return type: " << typeName(signature.returnType)
                         << '\n';
  body.print(out, depth + 1);
}

void Program::print(std::ostream &out) const {
  for (const auto &item : items) {
    if (const auto *function = std::get_if<Function>(&item)) {
      function->print(out, 0);
    } else {
      out << "TopLevelExpression\n";
      std::get<ExprPtr>(item)->print(out, 1);
    }
  }
}

} // namespace toy
