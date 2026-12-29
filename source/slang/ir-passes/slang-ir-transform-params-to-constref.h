// source\slang\slang-ir-transform-params-to-constref.h
#pragma once

#include "slang/ir/slang-ir.h"

namespace Slang
{
class DiagnosticSink;

// Transform by-value aggregate `in` parameters of ordinary (non-entry-point) functions into
// `borrow in` parameters, so that callers pass an address instead of a copy of the value.
SlangResult transformByValueParamsToBorrows(IRModule* module, DiagnosticSink* sink);

SlangResult translateEntryPointInParamToBorrow(IRModule* module, DiagnosticSink* sink);

} // namespace Slang
