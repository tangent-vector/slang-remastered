// slang-ir-specialize-resources.h
#pragma once

namespace Slang
{
struct CodeGenContext;
struct IRModule;
struct IRType;

/// Specialize calls to functions with resource-type parameters.
///
/// For any function that has resource-type input parameters that
/// would be invalid on the chosen target, this pass will rewrite
/// any call sites that pass suitable arguments (e.g., direct
/// references to global shader parameters) to instead call
/// a specialized variant of the function that does not have
/// those resource parameters (and instead, e.g, refers to the
/// global shader parameters directly).
///
bool specializeResourceParameters(CodeGenContext* codeGenContext, IRModule* module);

/// Specialize resource selections, inputs, and outputs until no transformation makes progress.
///
/// The operation simplifies the module after each successful specialization or inlining round. If
/// a resource output cannot be reconstructed at its call sites, it tries to inline direct calls to
/// the function and retry specialization. Returns whether the module changed.
bool specializeResourceUsage(IRModule* irModule, CodeGenContext* codeGenContext);

bool isIllegalGLSLParameterType(IRType* type);
bool isIllegalSPIRVParameterType(IRType* type, bool isArray);

} // namespace Slang
