#pragma once

namespace Slang
{
struct IRModule;
class DiagnosticSink;
class TargetRequest;

/// Diagnose instructions and types that the target cannot represent. The checks run at the end of
/// `linkAndOptimizeIR`, after address-space specialization, so they see the IR that the emitter
/// receives. They only reject input: a shader that passes them compiles the same way when they are
/// skipped, as they are under `-minimum-slang-optimization`.
void checkUnsupportedInst(IRModule* module, TargetRequest* target, DiagnosticSink* sink);

/// Diagnose each `constexpr*TargetDefined` instruction as an expression that is not a compile-time
/// constant (E40012). Such an instruction represents a constant expression, such as the array size
/// in `int data[N << S]` with `N = 1` and `S = 32`, whose value is target-defined and can never be
/// evaluated.
///
/// `linkAndOptimizeIR` runs the check after SCCP and before passes that need the value, such as
/// the buffer element type lowering, which reads array sizes. The check runs in every optimization
/// mode, because those passes run in every mode. `checkUnsupportedInst` reports the other
/// unevaluated constant expressions later.
void checkUnevaluableConstExprInsts(IRModule* module, DiagnosticSink* sink);

/// Diagnose every class in `module` if `target` cannot represent class instances; see
/// `doesTargetSupportClassInstances`.
///
/// The check runs after linking, specialization and dead-code elimination, when the classes that
/// remain are the ones that the generated code uses. A class that nothing uses is gone by then,
/// together with the destroy function that the front end generated for it.
///
/// The check is a backstop. The front end already rejects a class used on an unsupported target,
/// because every class requires the capability `cpu_host_cpp`. This check reports a class only
/// when that capability check is turned off (`-ignore-capabilities`) or lets the use through,
/// so that no target receives a class that it cannot represent.
void checkUnsupportedClassTypes(IRModule* module, TargetRequest* target, DiagnosticSink* sink);

/// Report E41048 for every `isUniquelyReferenced` whose operand is not the address of a counted
/// reference, in the functions and in the initializers of the global variables of `module`.
///
/// A target that supports class instances runs the check once `lowerOptionalType` and
/// `lowerComInterfaces` are done, which is when the code is specialized and every counted
/// reference has a type for which `isCountedReferenceType` holds.
void checkIsUniquelyReferencedOperands(IRModule* module, DiagnosticSink* sink);
} // namespace Slang
