// slang-ir-ray-tracing-legalize.h
#pragma once

#include "core/slang-basic.h"

namespace Slang
{

class TargetProgram;
struct IRModule;

/// Adapt ray/callable payloads at native target interfaces. Empty payloads get physical storage:
/// GLSL/SPIR-V use nonempty dummy structs. Original empty types, copies, and ordinary helper
/// parameters remain unchanged for normal type legalization to erase.
/// Run after specialization and before type legalization.
void legalizeRayTracingPayloads(IRModule* module, TargetProgram* targetProgram);

} // namespace Slang
