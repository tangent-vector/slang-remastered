//TEST:SIMPLE(filecheck=CHECK): -target spirv

// Negative gate (issue #11538).
//
// Without `[Shader64BitIndexing]` (and without the `spvShader64BitIndexingEXT` capability anywhere
// in the call graph), none of the capability, extension, or execution mode may appear. This guards
// that the emission is opt-in and is not produced unconditionally for every SPIR-V entry point.

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[dispatchThreadID.x] = int(dispatchThreadID.x);
}

// CHECK-NOT: Shader64BitIndexingEXT
// CHECK-NOT: SPV_EXT_shader_64bit_indexing
