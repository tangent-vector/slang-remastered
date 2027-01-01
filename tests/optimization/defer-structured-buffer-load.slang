//TEST:SIMPLE(filecheck=SPV): -target spirv -O3

// Test that we can defer loading big structured buffer elements.

struct Bottom
{
    var bigArray : float[1024];
    func bottomGetValue(index : int) -> float { return bigArray[index]; }
}

struct Root
{
    var bottom : Bottom;
}

param sb : StructuredBuffer<Root>;

param outputBuffer : RWStructuredBuffer<float>;

// Check that we don't load the entire `Root` struct and then do ElementExtract to get to `bigArray[0]`.
// Instead we use access chain all the way to point to the required array element, and load just a single float.

// SPV: OpEntryPoint
// SPV: %[[SBPTRARRAY:[A-Za-z0-9_]+]] = OpAccessChain %_ptr_StorageBuffer__arr_float_int_1024
// SPV: %[[SBPTR:[A-Za-z0-9_]+]] = OpAccessChain %_ptr_StorageBuffer_float %[[SBPTRARRAY]]
// SPV: %[[VALUE:[A-Za-z0-9_]+]] = OpLoad %float %[[SBPTR]]
// SPV: OpStore %{{.*}} %[[VALUE]]

// CUDA: __device__ float Bottom_bottomGetValue{{.*}}(uint [[PARAM0:[A-Za-z0-9_]+]], int [[PARAM1:[A-Za-z0-9_]+]])
// CUDA:  __ldg(&(&(&(globalParams_0->sb_0){{\[}}[[PARAM0]]{{\]}})->bottom_0)->bigArray_0{{\[}}[[PARAM1]]{{\]}});

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point compute_main([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[0] = sb[tid.x].bottom.bottomGetValue(0);
}
