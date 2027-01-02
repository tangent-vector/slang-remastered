//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry computeMain -stage compute -capability spvShader64BitIndexingEXT

// Emission driven by the capability atom rather than the attribute (issue #11538).
//
// Entry-point lowering decides whether to attach the decoration by checking for the
// `spvShader64BitIndexingEXT` atom in the entry point's inferred requirement set, not by looking
// for the `[Shader64BitIndexing]` attribute specifically. Requesting the atom directly with
// `[require(spvShader64BitIndexingEXT)]` on a callee therefore drives the same
// capability/extension/execution-mode emission on the entry point. This also guards the atom's
// existence in slang-capabilities.capdef: removing it makes `[require(...)]` an unknown-capability
// error and this file fails to compile. `-capability` keeps the `[require]` from tripping the
// implicit-capability-upgrade warning under restrictive capability checking.

param outputBuffer : RWStructuredBuffer<int>;

[require(spvShader64BitIndexingEXT)]
func requireShader64BitIndexing(n : int) -> int
{
    return n * 2;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var i : int = int(dispatchThreadID.x);
    outputBuffer[i] = requireShader64BitIndexing(outputBuffer[i]);
}

// CHECK-DAG: OpCapability Shader64BitIndexingEXT
// CHECK-DAG: OpExtension "SPV_EXT_shader_64bit_indexing"
// CHECK-DAG: OpExecutionMode %computeMain Shader64BitIndexingEXT
