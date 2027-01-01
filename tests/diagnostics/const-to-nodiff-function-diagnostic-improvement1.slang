//TEST:SIMPLE(filecheck=CHECK,exit-code=2):


// Similar to const-to-nodiff-function-diagnostic-improvement.slang, but with a CoopVec type
// to reproduce a more realistic scenario.
// CoopVec now gets its differentiability and exp derivative from the core metadata, so this
// diagnostic no longer needs local stand-ins for those declarations.

[Differentiable]
func eval<T : __BuiltinFloatingPointType, let K : int>(x : CoopVec<T, K>) -> CoopVec<T, K>
{
    // CHECK-NOT: error[E41022]
    return exp(x) - CoopVec<T, K>(1.0);
}

[Differentiable]
func eval1<T : __BuiltinFloatingPointType, let K : int>(x : CoopVec<T, K>) -> CoopVec<T, K>
{
    // CHECK: error[E41022]: derivative cannot be propagated through non-differentiable call
    return exp(x) - CoopVec<T, K>(x[0]);
}


param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : uint)
{
    var x = diffPair(CoopVec<float, 2>(2.0f), CoopVec<float, 2>(1.0f));
    bwd_diff(eval)(x, CoopVec<float, 2>(1.0f));

    output[0] = x.d[0];

    var x1 = diffPair(CoopVec<float, 2>(2.0f), CoopVec<float, 2>(1.0f));
    bwd_diff(eval1)(x1, CoopVec<float, 2>(1.0f));
    output[1] = x1.d[1];
}

