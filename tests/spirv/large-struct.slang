//TEST:SIMPLE(filecheck=CHECK): -target spirv -profile glsl_460
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF, cache-device=false):-output-using-type -xslang -g0

// Check that when generating spirv directly, we do not load the entire big array
// from the constant buffer into registers.

struct WorkData
{
    var A : float[2*4];
    var B : float[1024];

    func Foo(i : uint) -> float { return A[i] * B[i]; }
}

//TEST_INPUT:set input = new WorkData{[1.0, 2.0, 3.0, 4.0], [10.0, 20.0, 30.0, 40.0]}
param input : ConstantBuffer<WorkData>;

//TEST_INPUT:set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param resultBuffer : RWStructuredBuffer<float>;

// CHECK-NOT: OpLoopMerge
// CHECK-NOT: OpCompositeConstruct
// CHECK-COUNT-1: OpStore

[shader("compute")]
[numthreads(2, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // BUF: 10.0
    // BUF: 40.0
    resultBuffer[tid.x] = input.Foo(tid.x);
}
