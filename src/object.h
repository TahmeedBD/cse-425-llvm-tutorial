#ifndef TOY_OBJECT_H
#define TOY_OBJECT_H

#include <string>

namespace toy {

struct GeneratedProgram;

void emitObject(GeneratedProgram program, const std::string &path);

} // namespace toy

#endif
