#ifndef TOY_CODEGEN_H
#define TOY_CODEGEN_H

#include "semantic.h"

#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace toy {

class CodegenError : public std::runtime_error {
public:
  SourceLocation location;

  CodegenError(SourceLocation location, const std::string &message)
      : std::runtime_error(message), location(location) {}
};

class CodeGenerator {
public:
  explicit CodeGenerator(std::string moduleName);

  void generate(const Program &program, const SemanticModel &semantics);
  const llvm::Module &module() const;

private:
  llvm::Type *llvmType(Type type) const;
  llvm::Function *declareFunction(const Signature &signature);
  void generateFunction(const Function &function);
  void generateTopLevelExpression(const Expr &expression);
  llvm::Value *generateExpression(const Expr &expression);
  void verifyFunction(const llvm::Function &function,
                      SourceLocation location) const;
  [[noreturn]] void fail(SourceLocation location,
                         const std::string &message) const;

  llvm::LLVMContext context_;
  std::unique_ptr<llvm::Module> module_;
  llvm::IRBuilder<> builder_;
  const SemanticModel *semantics_ = nullptr;
  std::unordered_map<std::string, llvm::Value *> variables_;
  unsigned expressionIndex_ = 0;
};

} // namespace toy

#endif
