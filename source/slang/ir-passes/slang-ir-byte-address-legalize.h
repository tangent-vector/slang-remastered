// slang-ir-byte-address-legalize.h
#pragma once

namespace Slang
{
class Session;
class TargetProgram;
struct IRModule;
class DiagnosticSink;

struct ByteAddressBufferLegalizationOptions
{
    /// Split every constant-size vector and array load/store into per-element accesses, even when
    /// the access is known to be aligned to its whole size.
    bool scalarizeVectorLoadStore = false;
    bool translateToStructuredBufferOps = false;
};

/// Legalize byte-address buffer `Load()` and `Store()` operations.
///
/// This function translates load/store operations that involve
/// aggregate types into primitive load-store operations on
/// scalar or vector types.
///
/// When `translateToStructuredBufferOps` is set, it also replaces each global
/// byte-address buffer parameter, including one that nothing uses, with an
/// equivalent structured-buffer parameter, so that no byte-address buffer
/// parameter reaches the emitter unless it still has a use this pass does not
/// translate.
///
void legalizeByteAddressBufferOps(
    IRModule* module,
    Session* session,
    TargetProgram* target,
    DiagnosticSink* sink,
    ByteAddressBufferLegalizationOptions const& options);
} // namespace Slang
