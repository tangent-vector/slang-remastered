//TEST:SIMPLE(filecheck=SPV): -target spirv-asm -entry linearMain -entry quadMain -O0
//TEST:SIMPLE(filecheck=SPV_EXCLUSIVE): -target spirv-asm -entry linearMain -entry quadMain -O0

// SPV-DAG: OpExecutionMode %linearMain DerivativeGroupLinearKHR
// SPV-DAG: OpExecutionMode %quadMain DerivativeGroupQuadsKHR

// Use a separate prefix so the negative checks cover the entire module.
// SPV_EXCLUSIVE-NOT: OpExecutionMode %linearMain DerivativeGroupQuadsKHR
// SPV_EXCLUSIVE-NOT: OpExecutionMode %quadMain DerivativeGroupLinearKHR

// GLSL_LINEAR: layout(derivative_group_linearNV) in;
// GLSL_LINEAR-NOT: derivative_group_
// GLSL_QUAD: layout(derivative_group_quadsNV) in;
// GLSL_QUAD-NOT: derivative_group_

param output : RWStructuredBuffer<float>;

[noinline]
func derivative(value : float) -> float
{
    return ddx(value);
}

[shader("compute")]
[numthreads(16, 1, 1)]
entry_point linearMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    output[tid.x] = derivative(float(tid.x));
}

[shader("compute")]
[numthreads(2, 2, 1)]
entry_point quadMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    output[tid.x] = derivative(float(tid.x));
}
