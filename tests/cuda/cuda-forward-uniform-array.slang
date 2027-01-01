//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK_RT):-compute -output-using-type -shaderobj

// A uniform array passed to a helper that takes it by borrow is passed by address, and Slang
// emits no per-thread copy of it. SIMPLE pins the emitted CUDA, and COMPARE_COMPUTE runs the
// kernel under NVRTC on a GPU runner and checks the result.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=output
//TEST_INPUT:set tensors = {10.0, 20.0, 30.0, 40.0}

// [noinline] keeps the kernel->helper boundary so the array is forwarded, not inlined.
[noinline]
func gather(tensors : float[4], i : uint) -> float
{
    return tensors[i] + tensors[(i + 1) % 4];
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain(
    [SystemValue("DispatchThreadID")] tid : uint,
    @Uniform tensors : float[4],
    @Uniform output : RWStructuredBuffer<float>)
{
    // tensors = [10,20,30,40]; out[i] = t[i] + t[(i+1)%4] = [30,50,70,50].
    // CHECK_RT: 30.0
    // CHECK_RT: 50.0
    // CHECK_RT: 70.0
    // CHECK_RT: 50.0
    output[tid] = gather(tensors, tid);
}

// CHECK: gather{{[A-Za-z0-9_]*}}(FixedArray<float, 4>{{.*}}*
// CHECK: __global__ void computeMain(FixedArray<float, 4>{{ +}}[[TENSORS:tensors_[0-9]+]], RWStructuredBuffer<float>

// No whole-array copy spilled before the forward; anchored on the type so reformatted spills trip it.
// CHECK-NOT: FixedArray<float, 4>{{.*}}= [[TENSORS]]
// CHECK: gather{{[A-Za-z0-9_]*}}(&[[TENSORS]]
