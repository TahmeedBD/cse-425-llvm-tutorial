#ifndef TOY_OPTIMIZER_H
#define TOY_OPTIMIZER_H

namespace llvm {
class Module;
}

namespace toy {

void optimizeIR(llvm::Module &module);

} // namespace toy

#endif
