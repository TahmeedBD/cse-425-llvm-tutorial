#ifndef TOY_CODEGEN_H
#define TOY_CODEGEN_H

#include "semantic.h"

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace toy {

class CodegenError : public std::runtime_error {
public:
  SourceLocation location;

  CodegenError(SourceLocation location, const std::string &message)
      : std::runtime_error(message), location(location) {}
};

struct TopLevelExpression {
  std::string symbol;
  Type type;
  SourceLocation location;
};

struct GeneratedProgram {
  explicit GeneratedProgram(const std::string &moduleName);
  GeneratedProgram(GeneratedProgram &&) = default;

  // Members are destroyed in reverse order so the module releases its context.
  std::unique_ptr<llvm::LLVMContext> context;
  std::unique_ptr<llvm::Module> module;
  std::vector<TopLevelExpression> expressions;
};

GeneratedProgram generateIR(const std::string &moduleName,
                            const Program &program,
                            const SemanticModel &semantics,
                            bool debugInfo = false);

} // namespace toy

#endif
