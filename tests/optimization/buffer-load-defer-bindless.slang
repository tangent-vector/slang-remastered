
//TEST:SIMPLE(filecheck=SPV): -target spirv -O3

// Check that we can specialize buffer loads through bindless handles, and
// do not load big struct elements into registers unnecessarily.

struct Bottom
{
    var bigArray : float[1024];
    func bottomGetValue(index : int) -> float { return bigArray[index]; }
}

struct Middle
{
    var bottom : Bottom;
    func middleGetValue(index : int) -> float { return bottom.bottomGetValue(index); }
}

struct Top
{
    var middle : StructuredBuffer<Middle>.Handle;

    // Calling `middleGetValue` on `middle[0]` should not causing the entire `Middle`
    // struct to be loaded into registers. Instead, we should be able to specialize
    // `middleGetValue` to take a `StructuredBuffer<Middle>.Handle` and an `int`
    // index, and recursively specialize `bottomGetValue` to only load the `Bottom.bigArray[index]` element.
    func topGetValue(index : int) -> float { return middle[0].middleGetValue(index); }
}

struct Root
{
    var top : Top;
}

param cb : ConstantBuffer<Root>;

param outputBuffer : RWStructuredBuffer<float>;

// SPV: OpEntryPoint
// SPV-NOT: OpLoad %Middle
// SPV: %[[REG:[A-Za-z0-9_]+]] = OpLoad %float
// SPV: OpStore {{.*}} %[[REG]]

// Check that the generated CUDA code contains a specialized `bottomGetValue` function that has
// the complete parameter list to access the `bigArray` element directly, without needing to load
// the entire `Bottom` struct from the caller.
//
// CUDA-DAG: __device__ float Bottom_bottomGetValue{{.*}}(StructuredBuffer<Middle{{.*}}> {{.*}}, int {{.*}}, int {{.*}})

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point compute_main([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[0] = cb.top.topGetValue(0);
}
