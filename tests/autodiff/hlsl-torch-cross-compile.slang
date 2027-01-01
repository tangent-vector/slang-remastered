//TEST:SIMPLE(filecheck=HLSL): -target spirv -line-directive-mode none -entry computeMain -stage compute

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[Differentiable]
func func1(x : float) -> float
{
    return x * 4;
}

[AutoPyBindCUDA]
[CUDAKernel]
func torchMain(v : TensorView<float>)
{
    v[0] = func1(v[0]);
    v[1] = func1(v[1]);
}

// Shouldn't see torchMain (or its transformations) anywhere in the HLSL output
// HLSL-NOT:torchMain
// HLSL:func1
// HLSL-NOT:torchMain
// HLSL:computeMain
// HLSL-NOT:torchMain

[Differentiable]
func func2(a : float) -> float
{
    return a;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(2.0, 1.0);
        var dpb : dpfloat = dpfloat(1.5, 1.0);

        outputBuffer[0] = fwd_diff(func1)(dpa).d;                 // Expect: 1
        outputBuffer[1] = fwd_diff(func2)(dpfloat(dpa.p, 0.0)).d;   // Expect: 0
    }
}

// Ensure that the generated CUDA and Torch kernels do have torchMain & its transformations

// TORCH:      {{^SLANG_PRELUDE_EXPORT$}}
// TORCH-NEXT: void __kernel__torchMain(TensorView {{[[:alnum:]_]+}});

// CUDA: __global__ void __kernel__torchMain(TensorView {{[[:alnum:]_]+}})
