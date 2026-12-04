#ifndef TOY_NATIVE_H
#define TOY_NATIVE_H

#include <llvm/ADT/StringRef.h>

namespace llvm {
class Function;
}

namespace toy {

void initializeNativeTarget();
void createNativeEntry(llvm::Function &callee, llvm::StringRef name);

} // namespace toy

#endif
