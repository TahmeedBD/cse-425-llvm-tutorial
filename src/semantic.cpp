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
      variables_.reset();
      analyzeExpression(*std::get<ExprPtr>(item));
    }
  }

  return model_;
}

void SemanticAnalyzer::analyzeFunction(const Function &function) {
  variables_.reset();
  for (const auto &parameter : function.signature.parameters)
    variables_.declare(parameter.name, {parameter.type, false});
  analyzeBlock(function.body, function.signature.returnType);
}

void SemanticAnalyzer::analyzeBlock(const Block &block, Type returnType) {
  for (const auto &statement : block.statements) {
    switch (statement->kind) {
    case StatementKind::Return: {
      const auto &value = *static_cast<const ReturnStmt &>(*statement).value;
      const Type actual = analyzeExpression(value);
      if (actual != returnType) {
        fail(value.location, "return type mismatch: expected " +
                                 std::string(typeName(returnType)) +
                                 ", found " + typeName(actual));
      }
      break;
    }
    case StatementKind::For:
      analyzeFor(static_cast<const ForStmt &>(*statement), returnType);
      break;
    case StatementKind::Expression:
      analyzeExpression(*static_cast<const ExpressionStmt &>(*statement).value);
      break;
    case StatementKind::Declaration:
      analyzeDeclaration(static_cast<const DeclarationStmt &>(*statement));
      break;
    case StatementKind::Assignment:
      analyzeAssignment(static_cast<const AssignmentStmt &>(*statement));
      break;
    }
  }
}

void SemanticAnalyzer::analyzeFor(const ForStmt &loop, Type returnType) {
  if (loop.counterType != Type::Float)
    fail(loop.location, "for counter must be declared float");
  if (analyzeExpression(*loop.initial) != Type::Float)
    fail(loop.initial->location, "for initializer must be float");

  variables_.push();
  variables_.declare(loop.counter, {loop.counterType, false});
  if (analyzeExpression(*loop.condition) != Type::Bool)
    fail(loop.condition->location, "for condition must be bool");
  if (loop.step && analyzeExpression(*loop.step) != Type::Float)
    fail(loop.step->location, "for step must be float");
  variables_.push();
  analyzeBlock(loop.body, returnType);
  variables_.pop();
  variables_.pop();
}

const SemanticAnalyzer::LocalBinding &
SemanticAnalyzer::findLocal(const std::string &name,
                            SourceLocation location) const {
  const auto *binding = variables_.find(name);
  if (!binding)
    fail(location, "unknown variable '" + name + "'");
  return *binding;
}

void SemanticAnalyzer::analyzeDeclaration(const DeclarationStmt &declaration) {
  const Type actual = analyzeExpression(*declaration.initializer);
  if (actual != declaration.type)
    fail(declaration.initializer->location,
         "initializer for '" + declaration.name + "' expects " +
             typeName(declaration.type) + ", found " + typeName(actual));
  if (!variables_.declare(declaration.name,
                          {declaration.type, declaration.isMutable}))
    fail(declaration.location,
         "duplicate local declaration '" + declaration.name + "'");
}

void SemanticAnalyzer::analyzeAssignment(const AssignmentStmt &assignment) {
  const auto &target = findLocal(assignment.name, assignment.location);
  if (!target.isMutable)
    fail(assignment.location,
         "cannot assign to read-only binding '" + assignment.name + "'");
  const Type actual = analyzeExpression(*assignment.value);
  if (actual != target.type)
    fail(assignment.value->location, "assignment to '" + assignment.name +
                                         "' expects " + typeName(target.type) +
                                         ", found " + typeName(actual));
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
    result = findLocal(variable.name, variable.location).type;
    break;
  }

  case ExprKind::Unary: {
    const auto &unary = static_cast<const UnaryExpr &>(expression);
    const Type operand = analyzeExpression(*unary.operand);
    if (unary.op == "not") {
      if (operand != Type::Bool)
        fail(unary.location, "operator 'not' requires a bool operand");
      result = Type::Bool;
      break;
    }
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

    if (op == "and" || op == "or") {
      if (left != Type::Bool || right != Type::Bool)
        fail(binary.location,
             "operator '" + op + "' requires two bool operands");
      result = Type::Bool;
    } else if (op == "+" || op == "-" || op == "*" || op == "/") {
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

  case ExprKind::If: {
    const auto &conditional = static_cast<const IfExpr &>(expression);
    if (analyzeExpression(*conditional.condition) != Type::Bool)
      fail(conditional.condition->location, "if condition must be bool");
    const Type thenType = analyzeExpression(*conditional.thenValue);
    const Type elseType = analyzeExpression(*conditional.elseValue);
    if (thenType != elseType)
      fail(conditional.elseValue->location,
           "if branches must have the same type: found " +
               std::string(typeName(thenType)) + " and " + typeName(elseType));
    result = thenType;
    break;
  }
  }

  model_.expressionTypes_.insert_or_assign(&expression, result);
  return result;
}

} // namespace toy
