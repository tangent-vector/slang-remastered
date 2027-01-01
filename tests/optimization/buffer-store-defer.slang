//TEST:SIMPLE(filecheck=SPV): -target spirv

struct Bottom
{
    var bigArray : float[1024];

    [mutating]
    func setVal(index : int, value : float) { bigArray[index] = value; }
}

struct Root
{
    var top : Bottom[2];
    [mutating]
    func setTopVal(x : int, y : int, value : float)
    {
        top[x].setVal(y, value);
    }
}

param sb : RWStructuredBuffer<Root>;

// Check that we don't load the entire `Root` struct, modify it, and then write it back.
// Instead we should generate a single store instruction to write the single float value
// directly to the buffer.

// SPV: OpEntryPoint
// SPV: OpLabel
// SPV-NEXT: OpAccessChain
// SPV-NOT: OpCompositeInsert
// SPV-NOT: OpLoad
// SPV: OpStore
// SPV-NOT: OpLoad
// SPV-NOT: OpCompositeInsert
// SPV: OpStore
// SPV: OpReturn

// CUDA: __device__ void Bottom_setVal_0(int [[INDEX0:[A-Za-z0-9_]+]], int [[INDEX1:[A-Za-z0-9_]+]], int [[INDEX2:[A-Za-z0-9_]+]], float [[VAL:[A-Za-z0-9_]+]])
// CUDA:  (&(&(globalParams{{.*}}->sb{{.*}}){{\[}}[[INDEX0]]{{\]}})->top{{.*}}{{\[}}[[INDEX1]]{{\]}})->bigArray{{.*}}{{\[}}[[INDEX2]]{{\]}} = [[VAL]];

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point compute_main([SystemValue("DispatchThreadID")] tid : uint3)
{
    sb[0].setTopVal(1, 2, 100.0f);

    sb[3].top[1].setVal(8, 200.0f);
}
