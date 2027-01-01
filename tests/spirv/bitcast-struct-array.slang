// Test that ineligible types (structs, arrays) do NOT use OpBitcast per SPIR-V spec
// Per spec: OpBitcast only allows "scalar or vector of numerical type" or pointers
// Structs and arrays are NOT eligible, so they MUST be lowered to component operations

//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK-DAG: OpBitcast %int %
// CHECK-DAG: OpBitcast %float %

// CHECK-DAG: OpShiftLeftLogical
// CHECK-DAG: OpBitwiseOr

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=OUT):-output-using-type

struct IntPair
{
    var x : int;
    var y : int;
}

struct FloatPair
{
    var a : float;
    var b : float;
}

//TEST_INPUT:ubuffer(data=[42 84 305419896 2596069104], stride=4):name=inputBuffer
param inputBuffer : RWStructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

// OUT: 42
// OUT: 84
// OUT: 305419896

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    // Use input data to prevent constant folding

    // Struct types - ineligible for optimization
    var ip : IntPair = IntPair(asint(inputBuffer[0]), asint(inputBuffer[1]));
    var fp : FloatPair = bit_cast<FloatPair>(ip);

    // Array types - ineligible for optimization
    var uintArray : uint[2] = uint[2](inputBuffer[2], inputBuffer[3]);
    var u64 : uint64_t = bit_cast<uint64_t>(uintArray);

    // Store results to prevent optimization
    outputBuffer[0] = asuint(fp.a);
    outputBuffer[1] = asuint(fp.b);
    outputBuffer[2] = uint(u64 & 0xFFFFFFFF);
}
