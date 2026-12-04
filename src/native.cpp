#include "native.h"
#include "codegen.h"

#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/Support/TargetSelect.h>

#include <vector>

namespace toy {

void initializeNativeTarget() {
  static const bool targetUnavailable =
      llvm::InitializeNativeTarget() ||
      llvm::InitializeNativeTargetAsmPrinter();
  if (targetUnavailable)
    throw CodegenError({}, "cannot initialize the LLVM native target");
}

void createNativeEntry(llvm::Function &callee, llvm::StringRef name) {
  llvm::IRBuilder<> builder(callee.getContext());
  const auto abiType = [&builder](llvm::Type *type) -> llvm::Type * {
    return type->isIntegerTy(1) ? builder.getInt32Ty() : type;
  };

  std::vector<llvm::Type *> parameterTypes;
  parameterTypes.reserve(callee.arg_size());
  for (const auto &argument : callee.args())
    parameterTypes.push_back(abiType(argument.getType()));

  auto *signature = llvm::FunctionType::get(abiType(callee.getReturnType()),
                                            parameterTypes, false);
  auto *entry = llvm::Function::Create(
      signature, llvm::Function::ExternalLinkage, name, callee.getParent());
  builder.SetInsertPoint(
      llvm::BasicBlock::Create(builder.getContext(), "entry", entry));

  std::vector<llvm::Value *> arguments;
  arguments.reserve(callee.arg_size());
  auto parameter = callee.arg_begin();
  for (auto &argument : entry->args()) {
    llvm::Value *value = &argument;
    if (parameter->getType()->isIntegerTy(1))
      value = builder.CreateICmpNE(value, builder.getInt32(0));
    arguments.push_back(value);
    ++parameter;
  }

  llvm::Value *result = builder.CreateCall(&callee, arguments);
  if (result->getType()->isIntegerTy(1))
    result = builder.CreateZExt(result, builder.getInt32Ty());
  builder.CreateRet(result);
}

} // namespace toy
