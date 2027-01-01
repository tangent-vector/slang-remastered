//TEST:COMPILE: tests/bugs/13306/static-array.slang -target spirv -profile cs_6_0 -entry main -validate-ir

// `MoveGlobalVarInitializationToEntryPointsPass` must expose array-valued initialization to
// `legalizeArrayReturnType` before HLSL emission. This also applies to ordinary `static` arrays.
param input : uint[2];
@Strand var copy : uint[2] = input;
param output : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    copy[1] += tid.x;
    output[tid.x] = copy[1];
}
