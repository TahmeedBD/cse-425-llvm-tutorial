#include "jit.h"
#include "codegen.h"
#include "optimizer.h"

#include <llvm/ExecutionEngine/Orc/LLJIT.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/Support/TargetSelect.h>

#include <cstdint>
#include <iomanip>
#include <limits>
#include <ostream>
#include <utility>

namespace toy {
namespace {

void prepareSymbols(GeneratedProgram &program) {
  // Keep source names separate from platform and C library symbols.
  constexpr char prefix[] = "__toy_jit.";
  auto &module = *program.module;
  for (auto &function : module)
    function.setName(llvm::Twine(prefix) + function.getName());

  llvm::IRBuilder<> builder(module.getContext());
  for (auto &expression : program.expressions) {
    expression.symbol.insert(0, prefix);
    if (expression.type != Type::Bool)
      continue;

    // An LLVM i1 does not by itself specify the native C++ bool return ABI.
    auto *callee = module.getFunction(expression.symbol);
    expression.symbol += ".native";
    auto *signature = llvm::FunctionType::get(builder.getInt32Ty(), false);
    auto *entry = llvm::Function::Create(
        signature, llvm::Function::ExternalLinkage, expression.symbol, module);
    builder.SetInsertPoint(
        llvm::BasicBlock::Create(module.getContext(), "entry", entry));
    auto *result = builder.CreateCall(callee);
    builder.CreateRet(builder.CreateZExt(result, builder.getInt32Ty()));
  }
}

} // namespace

void runProgram(GeneratedProgram program, std::ostream &output) {
  if (program.expressions.empty())
    return;

  static const bool targetUnavailable =
      llvm::InitializeNativeTarget() ||
      llvm::InitializeNativeTargetAsmPrinter();
  if (targetUnavailable)
    throw CodegenError({}, "cannot initialize the LLVM native target");

  auto jit = llvm::orc::LLJITBuilder().create();
  if (!jit)
    throw CodegenError({}, "cannot create LLVM JIT: " +
                               llvm::toString(jit.takeError()));

  program.module->setDataLayout((*jit)->getDataLayout());
  program.module->setTargetTriple((*jit)->getTargetTriple());
  prepareSymbols(program);
  optimizeIR(*program.module);

  llvm::orc::ThreadSafeModule module(std::move(program.module),
                                     std::move(program.context));
  if (auto error = (*jit)->addIRModule(std::move(module)))
    throw CodegenError({}, "cannot load LLVM JIT module: " +
                               llvm::toString(std::move(error)));

  for (const auto &expression : program.expressions) {
    auto address = (*jit)->lookup(expression.symbol);
    if (!address)
      throw CodegenError(expression.location,
                         "cannot resolve JIT expression: " +
                             llvm::toString(address.takeError()));

    if (expression.type == Type::Bool) {
      const auto value = address->toPtr<std::uint32_t (*)()>()();
      output << (value ? "true" : "false") << '\n';
    } else {
      const auto value = address->toPtr<double (*)()>()();
      output << std::setprecision(std::numeric_limits<double>::max_digits10)
             << value << '\n';
    }
  }
}

} // namespace toy
