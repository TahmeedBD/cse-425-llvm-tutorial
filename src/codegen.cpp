#include "codegen.h"
#include "debug_info.h"

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/raw_ostream.h>

#include <vector>

namespace toy {

GeneratedProgram::GeneratedProgram(const std::string &moduleName)
    : context(std::make_unique<llvm::LLVMContext>()),
      module(std::make_unique<llvm::Module>(moduleName, *context)) {}

namespace {

[[noreturn]] void fail(SourceLocation location, const std::string &message) {
  throw CodegenError(location, message);
}

class CodeGenerator {
public:
  CodeGenerator(GeneratedProgram &output, const SemanticModel &semantics,
                bool debugInfo)
      : module_(*output.module), builder_(*output.context),
        semantics_(semantics), expressions_(output.expressions) {
    if (debugInfo)
      debug_ = std::make_unique<DebugInfo>(module_, builder_);
  }

  void generate(const Program &program);

private:
  llvm::Type *llvmType(Type type);
  llvm::Function *declareFunction(const Signature &signature);
  void generateFunction(const Function &function);
  void generateBlock(const Block &block);
  void generateFor(const ForStmt &loop);
  void generateDeclaration(const DeclarationStmt &declaration);
  void generateAssignment(const AssignmentStmt &assignment);
  void generateTopLevelExpression(const Expr &expression);
  llvm::AllocaInst *storeLocal(llvm::Value *value, const std::string &name);
  llvm::Value *findLocal(const std::string &name,
                         SourceLocation location) const;
  llvm::Value *generateExpression(const Expr &expression);
  llvm::Value *generateIf(const IfExpr &conditional);
  llvm::Value *generateLogical(const BinaryExpr &binary);
  void verifyFunction(const llvm::Function &function,
                      SourceLocation location) const;
  void setLocation(SourceLocation location);

  llvm::Module &module_;
  llvm::IRBuilder<> builder_;
  const SemanticModel &semantics_;
  std::vector<TopLevelExpression> &expressions_;
  LocalScopes<llvm::Value *> variables_;
  std::unique_ptr<DebugInfo> debug_;
};

llvm::Type *CodeGenerator::llvmType(Type type) {
  switch (type) {
  case Type::Float:
    return builder_.getDoubleTy();
  case Type::Bool:
    return builder_.getInt1Ty();
  }
  return nullptr;
}

llvm::Function *CodeGenerator::declareFunction(const Signature &signature) {
  std::vector<llvm::Type *> parameterTypes;
  parameterTypes.reserve(signature.parameters.size());
  for (const auto &parameter : signature.parameters)
    parameterTypes.push_back(llvmType(parameter.type));

  auto *functionType = llvm::FunctionType::get(llvmType(signature.returnType),
                                               parameterTypes, false);
  auto *function = llvm::Function::Create(
      functionType, llvm::Function::ExternalLinkage, signature.name, module_);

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

void CodeGenerator::generate(const Program &program) {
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

  if (debug_)
    debug_->finalize();

  std::string diagnostic;
  llvm::raw_string_ostream output(diagnostic);
  if (llvm::verifyModule(module_, &output)) {
    output.flush();
    fail({}, "LLVM module verification failed: " + diagnostic);
  }
}

void CodeGenerator::generateFunction(const Function &function) {
  auto *irFunction = module_.getFunction(function.signature.name);
  if (irFunction == nullptr)
    fail(function.signature.location,
         "internal error: missing LLVM function declaration");
  if (!irFunction->empty())
    fail(function.signature.location,
         "internal error: LLVM function already has a body");

  auto *entry =
      llvm::BasicBlock::Create(builder_.getContext(), "entry", irFunction);
  builder_.SetInsertPoint(entry);
  variables_.reset();
  if (debug_)
    debug_->beginFunction(*irFunction, function.signature,
                          function.body.location);

  unsigned index = 0;
  auto parameter = function.signature.parameters.begin();
  for (auto &argument : irFunction->args()) {
    llvm::Value *binding = &argument;
    if (debug_) {
      binding = storeLocal(&argument, parameter->name);
      debug_->declareParameter(binding, *parameter, ++index);
    }
    variables_.declare(parameter->name, binding);
    ++parameter;
  }

  generateBlock(function.body);
  if (debug_)
    debug_->endFunction(*irFunction);
  verifyFunction(*irFunction, function.signature.location);
}

void CodeGenerator::generateBlock(const Block &block) {
  auto *entryScope = debug_ ? debug_->scope() : nullptr;
  for (const auto &statement : block.statements) {
    switch (statement->kind) {
    case StatementKind::Return: {
      auto *value = generateExpression(
          *static_cast<const ReturnStmt &>(*statement).value);
      setLocation(statement->location);
      builder_.CreateRet(value);
      break;
    }
    case StatementKind::For:
      generateFor(static_cast<const ForStmt &>(*statement));
      break;
    case StatementKind::Expression:
      generateExpression(
          *static_cast<const ExpressionStmt &>(*statement).value);
      break;
    case StatementKind::Declaration:
      generateDeclaration(static_cast<const DeclarationStmt &>(*statement));
      break;
    case StatementKind::Assignment:
      generateAssignment(static_cast<const AssignmentStmt &>(*statement));
      break;
    }
  }
  if (debug_)
    debug_->setScope(entryScope);
}

void CodeGenerator::generateFor(const ForStmt &loop) {
  auto *outerScope = debug_ ? debug_->scope() : nullptr;
  auto *initial = generateExpression(*loop.initial);
  auto *preheader = builder_.GetInsertBlock();
  auto *function = preheader->getParent();
  auto &context = builder_.getContext();
  auto *header = llvm::BasicBlock::Create(context, "for.header", function);
  auto *body = llvm::BasicBlock::Create(context, "for.body", function);
  auto *exit = llvm::BasicBlock::Create(context, "for.exit", function);

  setLocation(loop.location);
  builder_.CreateBr(header);
  builder_.SetInsertPoint(header);
  auto *counter =
      builder_.CreatePHI(llvmType(loop.counterType), 2, loop.counter);
  counter->addIncoming(initial, preheader);

  variables_.push();
  llvm::Value *binding = counter;
  if (debug_) {
    binding = storeLocal(counter, loop.counter);
    debug_->pushScope(loop.location);
    debug_->declareLocal(binding, loop.counter, loop.counterType,
                         loop.location);
  }
  variables_.declare(loop.counter, binding);
  auto *condition = generateExpression(*loop.condition);
  setLocation(loop.condition->location);
  builder_.CreateCondBr(condition, body, exit);

  builder_.SetInsertPoint(body);
  variables_.push();
  auto *counterScope = debug_ ? debug_->scope() : nullptr;
  if (debug_)
    debug_->pushScope(loop.body.location);
  generateBlock(loop.body);
  if (debug_)
    debug_->setScope(counterScope);
  variables_.pop();
  llvm::Value *step = loop.step
                          ? generateExpression(*loop.step)
                          : llvm::ConstantFP::get(counter->getType(), 1.0);
  setLocation(loop.step ? loop.step->location : loop.location);
  auto *next = builder_.CreateFAdd(counter, step, "for.next");
  // Nested control flow can leave the builder in a different body block.
  counter->addIncoming(next, builder_.GetInsertBlock());
  builder_.CreateBr(header);

  variables_.pop();
  if (debug_)
    debug_->setScope(outerScope);
  builder_.SetInsertPoint(exit);
}

llvm::AllocaInst *CodeGenerator::storeLocal(llvm::Value *value,
                                            const std::string &name) {
  auto &entry = builder_.GetInsertBlock()->getParent()->getEntryBlock();
  llvm::IRBuilder<> entryBuilder(&entry, entry.begin());
  entryBuilder.SetCurrentDebugLocation({});
  auto *slot =
      entryBuilder.CreateAlloca(value->getType(), nullptr, name + ".addr");
  builder_.CreateStore(value, slot);
  return slot;
}

void CodeGenerator::generateDeclaration(const DeclarationStmt &declaration) {
  auto *initial = generateExpression(*declaration.initializer);
  setLocation(declaration.location);
  llvm::Value *binding = initial;
  if (declaration.isMutable || debug_)
    binding = storeLocal(initial, declaration.name);
  if (debug_) {
    // A shadowing binding becomes visible after its initializer has run.
    debug_->pushScope(declaration.location);
    debug_->declareLocal(binding, declaration.name, declaration.type,
                         declaration.location);
  }
  variables_.declare(declaration.name, binding);
}

void CodeGenerator::generateAssignment(const AssignmentStmt &assignment) {
  auto *binding = findLocal(assignment.name, assignment.location);
  auto *slot = llvm::dyn_cast<llvm::AllocaInst>(binding);
  if (!slot)
    fail(assignment.location, "internal error: missing mutable storage for '" +
                                  assignment.name + "'");
  auto *value = generateExpression(*assignment.value);
  setLocation(assignment.location);
  builder_.CreateStore(value, slot);
}

llvm::Value *CodeGenerator::generateIf(const IfExpr &conditional) {
  auto *condition = generateExpression(*conditional.condition);
  auto *function = builder_.GetInsertBlock()->getParent();
  auto &context = builder_.getContext();
  auto *thenBlock = llvm::BasicBlock::Create(context, "if.then", function);
  auto *elseBlock = llvm::BasicBlock::Create(context, "if.else", function);
  auto *merge = llvm::BasicBlock::Create(context, "if.merge", function);
  setLocation(conditional.condition->location);
  builder_.CreateCondBr(condition, thenBlock, elseBlock);

  builder_.SetInsertPoint(thenBlock);
  auto *thenValue = generateExpression(*conditional.thenValue);
  setLocation(conditional.thenValue->location);
  builder_.CreateBr(merge);
  auto *thenEnd = builder_.GetInsertBlock();

  builder_.SetInsertPoint(elseBlock);
  auto *elseValue = generateExpression(*conditional.elseValue);
  setLocation(conditional.elseValue->location);
  builder_.CreateBr(merge);
  auto *elseEnd = builder_.GetInsertBlock();

  builder_.SetInsertPoint(merge);
  setLocation(conditional.location);
  auto *result = builder_.CreatePHI(llvmType(semantics_.typeOf(conditional)), 2,
                                    "if.value");
  result->addIncoming(thenValue, thenEnd);
  result->addIncoming(elseValue, elseEnd);
  return result;
}

llvm::Value *CodeGenerator::generateLogical(const BinaryExpr &binary) {
  auto *left = generateExpression(*binary.left);
  auto *leftEnd = builder_.GetInsertBlock();
  auto *function = leftEnd->getParent();
  auto &context = builder_.getContext();
  auto *rightBlock = llvm::BasicBlock::Create(context, "logic.rhs", function);
  auto *merge = llvm::BasicBlock::Create(context, "logic.merge", function);

  const bool isOr = binary.op == "or";
  setLocation(binary.location);
  if (isOr)
    builder_.CreateCondBr(left, merge, rightBlock);
  else
    builder_.CreateCondBr(left, rightBlock, merge);

  builder_.SetInsertPoint(rightBlock);
  auto *right = generateExpression(*binary.right);
  auto *rightEnd = builder_.GetInsertBlock();
  setLocation(binary.right->location);
  builder_.CreateBr(merge);

  builder_.SetInsertPoint(merge);
  setLocation(binary.location);
  auto *result = builder_.CreatePHI(builder_.getInt1Ty(), 2, "logic.value");
  result->addIncoming(builder_.getInt1(isOr), leftEnd);
  result->addIncoming(right, rightEnd);
  return result;
}

void CodeGenerator::generateTopLevelExpression(const Expr &expression) {
  const Type resultType = semantics_.typeOf(expression);
  auto *functionType = llvm::FunctionType::get(llvmType(resultType), false);
  const std::string name = "__toy_expr." + std::to_string(expressions_.size());
  auto *function = llvm::Function::Create(
      functionType, llvm::Function::ExternalLinkage, name, module_);
  auto *entry =
      llvm::BasicBlock::Create(builder_.getContext(), "entry", function);
  builder_.SetInsertPoint(entry);
  variables_.reset();
  builder_.CreateRet(generateExpression(expression));
  verifyFunction(*function, expression.location);
  expressions_.push_back({name, resultType, expression.location});
}

llvm::Value *CodeGenerator::findLocal(const std::string &name,
                                      SourceLocation location) const {
  const auto binding = variables_.find(name);
  if (!binding)
    fail(location, "internal error: missing variable '" + name + "'");
  return *binding;
}

void CodeGenerator::setLocation(SourceLocation location) {
  if (debug_)
    debug_->setLocation(location);
}

llvm::Value *CodeGenerator::generateExpression(const Expr &expression) {
  switch (expression.kind) {
  case ExprKind::Number: {
    const auto &number = static_cast<const NumberExpr &>(expression);
    return llvm::ConstantFP::get(llvmType(Type::Float), number.value);
  }

  case ExprKind::Boolean: {
    const auto &boolean = static_cast<const BooleanExpr &>(expression);
    return llvm::ConstantInt::get(llvmType(Type::Bool), boolean.value ? 1 : 0);
  }

  case ExprKind::Variable: {
    const auto &variable = static_cast<const VariableExpr &>(expression);
    auto *binding = findLocal(variable.name, variable.location);
    setLocation(variable.location);
    if (auto *slot = llvm::dyn_cast<llvm::AllocaInst>(binding))
      return builder_.CreateLoad(slot->getAllocatedType(), slot, variable.name);
    return binding;
  }

  case ExprKind::Unary: {
    const auto &unary = static_cast<const UnaryExpr &>(expression);
    auto *operand = generateExpression(*unary.operand);
    setLocation(unary.location);
    if (unary.op == "-")
      return builder_.CreateFNeg(operand, "negtmp");
    if (unary.op == "not")
      return builder_.CreateNot(operand, "nottmp");
    fail(unary.location, "unsupported unary operator '" + unary.op + "'");
  }

  case ExprKind::Binary: {
    const auto &binary = static_cast<const BinaryExpr &>(expression);
    const auto &op = binary.op;
    if (op == "and" || op == "or")
      return generateLogical(binary);
    auto *left = generateExpression(*binary.left);
    auto *right = generateExpression(*binary.right);
    setLocation(binary.location);

    if (op == "+")
      return builder_.CreateFAdd(left, right, "addtmp");
    if (op == "-")
      return builder_.CreateFSub(left, right, "subtmp");
    if (op == "*")
      return builder_.CreateFMul(left, right, "multmp");
    if (op == "/")
      return builder_.CreateFDiv(left, right, "divtmp");

    const bool booleanOperands = semantics_.typeOf(*binary.left) == Type::Bool;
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
    auto *callee = module_.getFunction(call.callee);
    if (callee == nullptr)
      fail(call.location,
           "internal error: missing LLVM function '" + call.callee + "'");

    std::vector<llvm::Value *> arguments;
    arguments.reserve(call.arguments.size());
    for (const auto &argument : call.arguments)
      arguments.push_back(generateExpression(*argument));
    setLocation(call.location);
    return builder_.CreateCall(callee, arguments, "calltmp");
  }

  case ExprKind::If:
    return generateIf(static_cast<const IfExpr &>(expression));
  }

  fail(expression.location, "internal error: unknown expression kind");
}

} // namespace

GeneratedProgram generateIR(const std::string &moduleName,
                            const Program &program,
                            const SemanticModel &semantics, bool debugInfo) {
  GeneratedProgram output(moduleName);
  CodeGenerator(output, semantics, debugInfo).generate(program);
  return output;
}

} // namespace toy
