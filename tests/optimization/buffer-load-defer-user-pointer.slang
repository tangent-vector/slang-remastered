//TEST:SIMPLE(filecheck=SPV): -target spirv

// Check that we can specialize buffer loads through user pointers, and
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
    var middle : StructuredBuffer<Middle*>.Handle;

    // Calling `middleGetValue` on `middle[0]` should not causing the entire `Middle`
    // struct to be loaded into registers. Instead, we should be able to specialize
    // `middleGetValue` to take a `Middle*` and recursively specialize `bottomGetValue`
    // to only load the `Bottom.bigArray[index]` element.
    func topGetValue(index : int) -> float { return middle[0].middleGetValue(index); }
}

struct Root
{
    var top : Top;
}

param cb : ConstantBuffer<Root>;

param outputBuffer : RWStructuredBuffer<float>;

// Check that the generated CUDA code never loads a `Middle` or `Bottom` struct into a local var.
// CUDA-NOT: Middle{{[_A-Za-z0-9]*}} {{[a-zA-Z0-9_]+}} =
// CUDA-NOT: Bottom{{[_A-Za-z0-9]*}} {{[a-zA-Z0-9_]+}} =
// CUDA-NOT: Top{{[_A-Za-z0-9]*}} {{[a-zA-Z0-9_]+}} =

// Check that the generated (unoptimized) SPIR-V contains a specialized Bottom_bottomGetValue function
// that takes in a Bottom* and use access chain to load the required array element directly, without
// needing to load the entire Bottom struct.
// SPV: %Bottom_bottomGetValue = OpFunction %float None
// SPV: OpFunctionParameter %_ptr_PhysicalStorageBuffer_Middle_natural
// SPV: %[[INDEX:[A-Za-z0-9_]+]] = OpFunctionParameter %int
// SPV: %[[PTR:[A-Za-z0-9_]+]] = OpAccessChain %_ptr_PhysicalStorageBuffer_float %{{.*}} %[[INDEX]]
// SPV: %[[VALUE:[A-Za-z0-9_]+]] = OpLoad %float %[[PTR]]
// SPV: OpReturnValue %[[VALUE]]

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point compute_main([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[0] = cb.top.topGetValue(0);
}
