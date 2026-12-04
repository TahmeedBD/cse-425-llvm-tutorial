#include "debug_info.h"
#include "codegen.h"

#include <llvm/ADT/SmallString.h>
#include <llvm/BinaryFormat/Dwarf.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>

#include <vector>

namespace toy {

DebugInfo::DebugInfo(llvm::Module &module, llvm::IRBuilderBase &ir)
    : metadata_(module), ir_(ir) {
  llvm::SmallString<128> path(module.getSourceFileName());
  if (auto error = llvm::sys::fs::make_absolute(path))
    throw CodegenError({},
                       "cannot resolve debug source path: " + error.message());

  file_ = metadata_.createFile(llvm::sys::path::filename(path),
                               llvm::sys::path::parent_path(path));
  metadata_.createCompileUnit(llvm::dwarf::DW_LANG_C, file_, "Toy compiler",
                              false, "", 0);
  module.addModuleFlag(llvm::Module::Warning, "Debug Info Version",
                       llvm::DEBUG_METADATA_VERSION);
  module.addModuleFlag(llvm::Module::Max, "Dwarf Version", 4);

  floatType_ =
      metadata_.createBasicType("float", 64, llvm::dwarf::DW_ATE_float);
  // An i1 stack slot occupies one byte.
  boolType_ = metadata_.createBasicType("bool", 8, llvm::dwarf::DW_ATE_boolean);
}

llvm::DIType *DebugInfo::debugType(Type type) const {
  return type == Type::Float ? floatType_ : boolType_;
}

void DebugInfo::beginFunction(llvm::Function &function,
                              const Signature &signature, SourceLocation body) {
  std::vector<llvm::Metadata *> types{debugType(signature.returnType)};
  for (const auto &parameter : signature.parameters)
    types.push_back(debugType(parameter.type));
  auto *type =
      metadata_.createSubroutineType(metadata_.getOrCreateTypeArray(types));
  auto *scope = metadata_.createFunction(
      file_, signature.name, "", file_, signature.location.line, type,
      body.line, llvm::DINode::FlagPrototyped,
      llvm::DISubprogram::SPFlagDefinition |
          llvm::DISubprogram::SPFlagLocalToUnit);
  function.setSubprogram(scope);
  scope_ = scope;
}

void DebugInfo::endFunction(llvm::Function &function) {
  scope_ = nullptr;
  ir_.SetCurrentDebugLocation({});
  metadata_.finalizeSubprogram(function.getSubprogram());
}

void DebugInfo::pushScope(SourceLocation location) {
  scope_ = metadata_.createLexicalBlock(scope_, file_, location.line,
                                        location.column);
}

const llvm::DILocation *
DebugInfo::debugLocation(SourceLocation location) const {
  return llvm::DILocation::get(ir_.getContext(), location.line, location.column,
                               scope_);
}

void DebugInfo::setLocation(SourceLocation location) {
  if (scope_)
    ir_.SetCurrentDebugLocation(llvm::DebugLoc(debugLocation(location)));
}

void DebugInfo::declare(llvm::Value *storage, llvm::DILocalVariable *variable,
                        SourceLocation location) {
  metadata_.insertDeclare(storage, variable, metadata_.createExpression(),
                          debugLocation(location), ir_.GetInsertBlock());
}

void DebugInfo::declareParameter(llvm::Value *storage,
                                 const Parameter &parameter, unsigned index) {
  auto *variable = metadata_.createParameterVariable(
      scope_, parameter.name, index, file_, parameter.location.line,
      debugType(parameter.type));
  declare(storage, variable, parameter.location);
}

void DebugInfo::declareLocal(llvm::Value *storage, const std::string &name,
                             Type type, SourceLocation location) {
  auto *variable = metadata_.createAutoVariable(scope_, name, file_,
                                                location.line, debugType(type));
  declare(storage, variable, location);
}

void DebugInfo::finalize() { metadata_.finalize(); }

} // namespace toy
