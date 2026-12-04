#ifndef TOY_DEBUG_INFO_H
#define TOY_DEBUG_INFO_H

#include "ast.h"

#include <llvm/IR/DIBuilder.h>

namespace llvm {
class IRBuilderBase;
}

namespace toy {

class DebugInfo {
public:
  DebugInfo(llvm::Module &module, llvm::IRBuilderBase &ir);

  void beginFunction(llvm::Function &function, const Signature &signature,
                     SourceLocation body);
  void endFunction(llvm::Function &function);
  void pushScope(SourceLocation location);
  llvm::DILocalScope *scope() const { return scope_; }
  void setScope(llvm::DILocalScope *scope) { scope_ = scope; }
  void setLocation(SourceLocation location);

  void declareParameter(llvm::Value *storage, const Parameter &parameter,
                        unsigned index);
  void declareLocal(llvm::Value *storage, const std::string &name, Type type,
                    SourceLocation location);
  void finalize();

private:
  llvm::DIType *debugType(Type type) const;
  const llvm::DILocation *debugLocation(SourceLocation location) const;
  void declare(llvm::Value *storage, llvm::DILocalVariable *variable,
               SourceLocation location);

  llvm::DIBuilder metadata_;
  llvm::IRBuilderBase &ir_;
  llvm::DIFile *file_;
  llvm::DIType *floatType_;
  llvm::DIType *boolType_;
  llvm::DILocalScope *scope_ = nullptr;
};

} // namespace toy

#endif
