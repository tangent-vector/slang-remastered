// Direct groupshared variables with interface types.
// Verifies that the type flow analysis properly handles loads from
// interface-typed global variables by enumerating conforming types,
// enabling dynamic dispatch without requiring struct wrapping.
//
// See https://github.com/shader-slang/slang/issues/10144
//
// The struct-wrapping workaround is validated by
// groupshared-struct-with-interface.slang.

// --- Scenario 1: Direct groupshared interface variable ---
//TEST:SIMPLE(filecheck=SPV1):-target spirv-asm -stage compute -entry scenario1

interface IValue
{
    func get() -> float;
}

struct ScalarValue : IValue
{
    var v : float;
    func get() -> float { return v; }
}

struct DoubleValue : IValue
{
    var v : float;
    func get() -> float { return v * 2.0; }
}

@Group var sharedVal : IValue;

param outputBuffer : RWStructuredBuffer<float>;

// SPV1: OpEntryPoint
// HLSL1: groupshared
[shader("compute")]
[numthreads(64, 1, 1)]
entry_point scenario1([SystemValue("DispatchThreadID")] tid : uint3)
{
    if (tid.x == 0)
        sharedVal = ScalarValue(42.0);
    else if (tid.x == 1)
        sharedVal = DoubleValue(10.0);
    GroupMemoryBarrierWithGroupSync();
    outputBuffer[tid.x] = sharedVal.get();
}

// --- Scenario 2: Groupshared array of interface-typed values ---
//TEST:SIMPLE(filecheck=SPV2):-target spirv-asm -stage compute -entry scenario2

@Group var sharedArray : IValue[4];

// SPV2: OpEntryPoint
// HLSL2: groupshared
[shader("compute")]
[numthreads(4, 1, 1)]
entry_point scenario2([SystemValue("DispatchThreadID")] tid : uint3)
{
    if (tid.x < 2)
        sharedArray[tid.x] = ScalarValue(float(tid.x));
    else
        sharedArray[tid.x] = DoubleValue(float(tid.x));
    GroupMemoryBarrierWithGroupSync();
    outputBuffer[tid.x] = sharedArray[tid.x].get();
}
