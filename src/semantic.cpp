#include "semantic.h"

#include <sstream>
#include <unordered_set>

namespace toy {
namespace {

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

const FunctionType *SemanticModel::findFunction(const std::string &name) const {
  const auto found = functions_.find(name);
  return found == functions_.end() ? nullptr : &found->second;
}

Type SemanticModel::typeOf(const Expr &expression) const {
  const auto found = expressionTypes_.find(&expression);
  if (found == expressionTypes_.end())
    throw std::logic_error("expression is missing semantic type information");
  return found->second;
}

[[noreturn]] void SemanticAnalyzer::fail(SourceLocation location,
                                         const std::string &message) const {
  throw SemanticError(location, message);
}

SemanticModel SemanticAnalyzer::analyze(const Program &program) {
  model_ = SemanticModel{};

  // Collect every signature before checking bodies. This permits recursion,
  // mutual recursion and references to functions defined later in the file.
  for (const auto &item : program.items) {
    const auto *function = std::get_if<Function>(&item);
    if (!function)
      continue;

    const auto &signature = function->signature;
    if (model_.functions_.count(signature.name) != 0)
      fail(signature.location,
           "duplicate function declaration '" + signature.name + "'");

    std::unordered_set<std::string> parameterNames;
    FunctionType functionType;
    functionType.returnType = signature.returnType;
    functionType.location = signature.location;
    for (const auto &parameter : signature.parameters) {
      if (!parameterNames.insert(parameter.name).second)
        fail(parameter.location,
             "duplicate parameter name '" + parameter.name + "'");
      functionType.parameters.push_back(parameter.type);
    }
    model_.functions_.emplace(signature.name, std::move(functionType));
  }

  for (const auto &item : program.items) {
    if (const auto *function = std::get_if<Function>(&item)) {
      analyzeFunction(*function);
    } else {
      variables_.clear();
      analyzeExpression(*std::get<ExprPtr>(item));
    }
  }

  return model_;
}

void SemanticAnalyzer::analyzeFunction(const Function &function) {
  variables_.clear();
  for (const auto &parameter : function.signature.parameters)
    variables_.emplace(parameter.name, parameter.type);

  for (const auto &statement : function.body.statements) {
    if (statement->kind != StatementKind::Return)
      fail(statement->location, "unsupported statement in function body");

    const auto &returnStatement = static_cast<const ReturnStmt &>(*statement);
    const Type actual = analyzeExpression(*returnStatement.value);
    const Type expected = function.signature.returnType;
    if (actual != expected) {
      fail(returnStatement.value->location,
           "return type mismatch: expected " + std::string(typeName(expected)) +
               ", found " + typeName(actual));
    }
  }
}

Type SemanticAnalyzer::analyzeExpression(const Expr &expression) {
  Type result = Type::Float;

  switch (expression.kind) {
  case ExprKind::Number:
    result = Type::Float;
    break;

  case ExprKind::Boolean:
    result = Type::Bool;
    break;

  case ExprKind::Variable: {
    const auto &variable = static_cast<const VariableExpr &>(expression);
    const auto found = variables_.find(variable.name);
    if (found == variables_.end())
      fail(variable.location, "unknown variable '" + variable.name + "'");
    result = found->second;
    break;
  }

  case ExprKind::Unary: {
    const auto &unary = static_cast<const UnaryExpr &>(expression);
    const Type operand = analyzeExpression(*unary.operand);
    if (unary.op != "-" || operand != Type::Float)
      fail(unary.location, "unary '-' requires a float operand");
    result = Type::Float;
    break;
  }

  case ExprKind::Binary: {
    const auto &binary = static_cast<const BinaryExpr &>(expression);
    const Type left = analyzeExpression(*binary.left);
    const Type right = analyzeExpression(*binary.right);
    const auto &op = binary.op;

    if (op == "+" || op == "-" || op == "*" || op == "/") {
      if (left != Type::Float || right != Type::Float)
        fail(binary.location,
             "operator '" + op + "' requires two float operands");
      result = Type::Float;
    } else if (op == "<" || op == "<=" || op == ">" || op == ">=") {
      if (left != Type::Float || right != Type::Float)
        fail(binary.location,
             "operator '" + op + "' requires two float operands");
      result = Type::Bool;
    } else if (op == "==" || op == "!=") {
      if (left != right)
        fail(binary.location,
             "operator '" + op + "' requires operands of the same type");
      result = Type::Bool;
    } else {
      fail(binary.location, "unsupported binary operator '" + op + "'");
    }
    break;
  }

  case ExprKind::Call: {
    const auto &call = static_cast<const CallExpr &>(expression);
    const auto *signature = model_.findFunction(call.callee);
    if (signature == nullptr)
      fail(call.location, "unknown function '" + call.callee + "'");
    if (call.arguments.size() != signature->parameters.size()) {
      std::ostringstream message;
      message << "function '" << call.callee << "' expects "
              << signature->parameters.size() << " arguments, found "
              << call.arguments.size();
      fail(call.location, message.str());
    }

    for (std::size_t i = 0; i < call.arguments.size(); ++i) {
      const Type actual = analyzeExpression(*call.arguments[i]);
      const Type expected = signature->parameters[i];
      if (actual != expected) {
        fail(call.arguments[i]->location,
             "argument " + std::to_string(i + 1) + " of '" + call.callee +
                 "' expects " + typeName(expected) + ", found " +
                 typeName(actual));
      }
    }
    result = signature->returnType;
    break;
  }
  }

  model_.expressionTypes_.insert_or_assign(&expression, result);
  return result;
}

} // namespace toy
