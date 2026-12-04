#ifndef TOY_JIT_H
#define TOY_JIT_H

#include <iosfwd>

namespace toy {

struct GeneratedProgram;

void runProgram(GeneratedProgram program, std::ostream &output);

} // namespace toy

#endif
