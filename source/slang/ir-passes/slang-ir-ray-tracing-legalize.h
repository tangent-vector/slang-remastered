// slang-ir-ray-tracing-legalize.h
#pragma once

#include "core/slang-basic.h"

namespace Slang
{

class TargetProgram;
struct IRModule;

/// Adapt ray/callable payloads at native target interfaces. Empty payloads get physical storage,
/// as nonempty dummy structs. Original empty types, copies, and ordinary helper
/// parameters remain unchanged for normal type legalization to erase.
/// Run after specialization and before type legalization. The pass does nothing unless the
/// target is a Khronos target.
void legalizeRayTracingPayloads(IRModule* module, TargetProgram* targetProgram);

} // namespace Slang
