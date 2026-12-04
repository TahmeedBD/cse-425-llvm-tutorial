#include "codegen.h"

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/raw_ostream.h>

#include <sstream>
#include <utility>
#include <vector>

namespace toy {

CodeGenerator::CodeGenerator(std::string moduleName)
    : module_(std::make_unique<llvm::Module>(moduleName, context_)),
      builder_(context_) {}

const llvm::Module &CodeGenerator::module() const { return *module_; }

[[noreturn]] void
CodeGenerator::fail(SourceLocation location,
                    const std::string &message) const {
  throw CodegenError(location, message);
}

llvm::Type *CodeGenerator::llvmType(Type type) const {
  switch (type) {
  case Type::Float:
    return llvm::Type::getDoubleTy(context_);
  case Type::Bool:
    return llvm::Type::getInt1Ty(context_);
  }
  return nullptr;
}

llvm::Function *
CodeGenerator::declareFunction(const Signature &signature) {
  std::vector<llvm::Type *> parameterTypes;
  parameterTypes.reserve(signature.parameters.size());
  for (const auto &parameter : signature.parameters)
    parameterTypes.push_back(llvmType(parameter.type));

  auto *functionType =
      llvm::FunctionType::get(llvmType(signature.returnType), parameterTypes,
                              false);
  auto *function = llvm::Function::Create(
      functionType, llvm::Function::ExternalLinkage, signature.name,
      module_.get());

  auto parameter = signature.parameters.begin();
  for (auto &argument : function->args()) {
    argument.setName(parameter->name);
    ++parameter;
  }
  return function;
}

void CodeGenerator::verifyFunction(const llvm::Function &function,
                                   SourceLocation location) const {
  std::string diagnostic;
  llvm::raw_string_ostream output(diagnostic);
  if (llvm::verifyFunction(function, &output)) {
    output.flush();
    fail(location, "LLVM function verification failed: " + diagnostic);
  }
}

void CodeGenerator::generate(const Program &program,
                             const SemanticModel &semantics) {
  module_ = std::make_unique<llvm::Module>(module_->getName(), context_);
  builder_.ClearInsertionPoint();
  semantics_ = &semantics;
  variables_.clear();
  expressionIndex_ = 0;

  // Declare all functions before emitting bodies so forward and recursive
  // calls resolve through the module's symbol table.
  for (const auto &item : program.items) {
    if (const auto *function = std::get_if<Function>(&item))
      declareFunction(function->signature);
  }

  for (const auto &item : program.items) {
    if (const auto *function = std::get_if<Function>(&item))
      generateFunction(*function);
  }

  for (const auto &item : program.items) {
    if (const auto *expression = std::get_if<ExprPtr>(&item))
      generateTopLevelExpression(**expression);
  }

  std::string diagnostic;
  llvm::raw_string_ostream output(diagnostic);
  if (llvm::verifyModule(*module_, &output)) {
    output.flush();
    fail({}, "LLVM module verification failed: " + diagnostic);
  }
}

void CodeGenerator::generateFunction(const Function &function) {
  auto *irFunction = module_->getFunction(function.signature.name);
  if (irFunction == nullptr)
    fail(function.signature.location,
         "internal error: missing LLVM function declaration");
  if (!irFunction->empty())
    fail(function.signature.location,
         "internal error: LLVM function already has a body");

  auto *entry = llvm::BasicBlock::Create(context_, "entry", irFunction);
  builder_.SetInsertPoint(entry);
  variables_.clear();

  auto parameter = function.signature.parameters.begin();
  for (auto &argument : irFunction->args()) {
    variables_.emplace(parameter->name, &argument);
    ++parameter;
  }

  for (const auto &statement : function.body.statements) {
    if (statement->kind != StatementKind::Return)
      fail(statement->location, "unsupported statement during code generation");
    const auto &returnStatement = static_cast<const ReturnStmt &>(*statement);
    auto *value = generateExpression(*returnStatement.value);
    builder_.CreateRet(value);
  }

  verifyFunction(*irFunction, function.signature.location);
}

void CodeGenerator::generateTopLevelExpression(const Expr &expression) {
  const Type resultType = semantics_->typeOf(expression);
  auto *functionType = llvm::FunctionType::get(llvmType(resultType), false);
  const std::string name =
      "__toy_expr." + std::to_string(expressionIndex_++);
  auto *function = llvm::Function::Create(
      functionType, llvm::Function::ExternalLinkage, name, module_.get());
  auto *entry = llvm::BasicBlock::Create(context_, "entry", function);
  builder_.SetInsertPoint(entry);
  variables_.clear();
  builder_.CreateRet(generateExpression(expression));
  verifyFunction(*function, expression.location);
}

llvm::Value *CodeGenerator::generateExpression(const Expr &expression) {
  switch (expression.kind) {
  case ExprKind::Number: {
    const auto &number = static_cast<const NumberExpr &>(expression);
    return llvm::ConstantFP::get(llvmType(Type::Float), number.value);
  }

  case ExprKind::Boolean: {
    const auto &boolean = static_cast<const BooleanExpr &>(expression);
    return llvm::ConstantInt::get(llvmType(Type::Bool),
                                  boolean.value ? 1 : 0);
  }

  case ExprKind::Variable: {
    const auto &variable = static_cast<const VariableExpr &>(expression);
    const auto found = variables_.find(variable.name);
    if (found == variables_.end())
      fail(variable.location,
           "internal error: missing variable '" + variable.name + "'");
    return found->second;
  }

  case ExprKind::Unary: {
    const auto &unary = static_cast<const UnaryExpr &>(expression);
    auto *operand = generateExpression(*unary.operand);
    if (unary.op == "-")
      return builder_.CreateFNeg(operand, "negtmp");
    fail(unary.location, "unsupported unary operator '" + unary.op + "'");
  }

  case ExprKind::Binary: {
    const auto &binary = static_cast<const BinaryExpr &>(expression);
    auto *left = generateExpression(*binary.left);
    auto *right = generateExpression(*binary.right);
    const auto &op = binary.op;

    if (op == "+")
      return builder_.CreateFAdd(left, right, "addtmp");
    if (op == "-")
      return builder_.CreateFSub(left, right, "subtmp");
    if (op == "*")
      return builder_.CreateFMul(left, right, "multmp");
    if (op == "/")
      return builder_.CreateFDiv(left, right, "divtmp");

    const bool booleanOperands =
        semantics_->typeOf(*binary.left) == Type::Bool;
    if (booleanOperands) {
      if (op == "==")
        return builder_.CreateICmpEQ(left, right, "cmptmp");
      if (op == "!=")
        return builder_.CreateICmpNE(left, right, "cmptmp");
    } else {
      if (op == "<")
        return builder_.CreateFCmpOLT(left, right, "cmptmp");
      if (op == "<=")
        return builder_.CreateFCmpOLE(left, right, "cmptmp");
      if (op == ">")
        return builder_.CreateFCmpOGT(left, right, "cmptmp");
      if (op == ">=")
        return builder_.CreateFCmpOGE(left, right, "cmptmp");
      if (op == "==")
        return builder_.CreateFCmpOEQ(left, right, "cmptmp");
      if (op == "!=")
        return builder_.CreateFCmpUNE(left, right, "cmptmp");
    }
    fail(binary.location, "unsupported binary operator '" + op + "'");
  }

  case ExprKind::Call: {
    const auto &call = static_cast<const CallExpr &>(expression);
    auto *callee = module_->getFunction(call.callee);
    if (callee == nullptr)
      fail(call.location,
           "internal error: missing LLVM function '" + call.callee + "'");

    std::vector<llvm::Value *> arguments;
    arguments.reserve(call.arguments.size());
    for (const auto &argument : call.arguments)
      arguments.push_back(generateExpression(*argument));
    return builder_.CreateCall(callee, arguments, "calltmp");
  }
  }

  fail(expression.location, "internal error: unknown expression kind");
}

} // namespace toy
