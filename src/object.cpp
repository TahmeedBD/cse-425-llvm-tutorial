#include "object.h"
#include "codegen.h"
#include "native.h"
#include "optimizer.h"

#include <llvm/ADT/SmallString.h>
#include <llvm/IR/DebugInfo.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/CodeGen.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/FileUtilities.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/Process.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/TargetParser/Host.h>

#include <memory>
#include <optional>
#include <system_error>
#include <utility>
#include <vector>

namespace toy {
namespace {

void exportFunctions(llvm::Module &module) {
  std::vector<std::pair<llvm::Function *, std::string>> exports;
  exports.reserve(module.size());
  for (auto &function : module) {
    exports.emplace_back(&function, ("toy_" + function.getName()).str());
    function.setName(llvm::Twine("__toy_aot.") + function.getName());
    function.setLinkage(llvm::Function::InternalLinkage);
  }
  // Vacate all source names before installing exports. A function named foo
  // and one named toy_foo both have distinct public symbols.
  for (const auto &[function, name] : exports)
    createNativeEntry(*function, name);
}

llvm::Error writeObject(llvm::Module &module, llvm::TargetMachine &target,
                        llvm::StringRef path) {
  namespace fs = llvm::sys::fs;
  fs::file_status status;
  const auto statusError = fs::status(path, status, false);
  if (statusError && statusError != std::errc::no_such_file_or_directory)
    return llvm::errorCodeToError(statusError);
  if (!statusError && fs::exists(status) && !fs::is_regular_file(status))
    return llvm::createStringError("destination must be a regular file");

  // Write next to the destination so publishing the finished object is one
  // rename.
  llvm::SmallString<128> temporary;
  int fd = -1;
  std::error_code error;
  do {
    temporary = llvm::sys::path::parent_path(path);
    llvm::sys::path::append(
        temporary,
        ".toy-object-" + std::to_string(llvm::sys::Process::GetRandomNumber()));
    error = fs::openFileForWrite(temporary, fd, fs::CD_CreateNew);
  } while (error == std::errc::file_exists);
  if (error)
    return llvm::errorCodeToError(error);

  llvm::FileRemover cleanup(temporary);
  llvm::raw_fd_ostream output(fd, true);
  llvm::legacy::PassManager passes;
  if (target.addPassesToEmitFile(passes, output, nullptr,
                                 llvm::CodeGenFileType::ObjectFile))
    return llvm::createStringError("native target cannot emit an object file");
  passes.run(module);
  output.close();
  if (output.has_error()) {
    error = output.error();
    output.clear_error();
    return llvm::errorCodeToError(error);
  }
  if (auto renameError = fs::rename(temporary, path))
    return llvm::errorCodeToError(renameError);
  cleanup.releaseFile();
  return llvm::Error::success();
}

} // namespace

void emitObject(GeneratedProgram program, const std::string &path) {
  if (!program.expressions.empty())
    throw CodegenError(program.expressions.front().location,
                       "top-level expressions are unavailable in object mode "
                       "(use --run to evaluate them)");

  initializeNativeTarget();
  const llvm::Triple triple(llvm::sys::getProcessTriple());
  std::string diagnostic;
  const auto *target = llvm::TargetRegistry::lookupTarget(triple, diagnostic);
  if (!target)
    throw CodegenError({}, "cannot find LLVM native target: " + diagnostic);
  auto &module = *program.module;
  const bool debugInfo = llvm::getDebugMetadataVersionFromModule(module) != 0;
  const auto level =
      debugInfo ? llvm::CodeGenOptLevel::None : llvm::CodeGenOptLevel::Default;
  const std::unique_ptr<llvm::TargetMachine> machine(
      target->createTargetMachine(triple, "generic", "", llvm::TargetOptions{},
                                  llvm::Reloc::PIC_, std::nullopt, level));
  if (!machine)
    throw CodegenError({}, "cannot create LLVM native target machine");

  module.setTargetTriple(triple);
  module.setDataLayout(machine->createDataLayout());
  exportFunctions(module);
  if (!debugInfo)
    optimizeIR(module);

  if (auto error = writeObject(module, *machine, path))
    throw CodegenError({}, "cannot write object file '" + path +
                               "': " + llvm::toString(std::move(error)));
}

} // namespace toy
