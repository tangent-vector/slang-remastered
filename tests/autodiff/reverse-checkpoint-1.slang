//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
[PreferCheckpoint]
func g(x : float) -> float
{
    return log(x);
}

//CHK: note: checkpointing context of 8 bytes associated with: 'f'
[BackwardDifferentiable]
func f(p : int, x : float) -> float
{
    var y : float = 1.0;
    // Test that phi parameter can be restored.
    if (p == 0)
        //CHK: 4 bytes ({{[a-zA-Z0-9_]+}})
        y = g(x);

    return y * y;
}

// Check that there are no calls to primal_g in bwd_f.

// CHECK: void s_bwdProp_f_{{[0-9]+}}
// CHECK-NOT: {{[_a-zA-Z0-9]+}} = s_apply_g_{{[0-9]+}}
// CHECK: return


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var dpa : dpfloat = dpfloat(2.0, 0.0);

    __bwd_diff(f)(0, dpa, 1.0f);
    outputBuffer[0] = dpa.d; // Expect: 1
}