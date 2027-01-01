//TEST:SIMPLE(diag=CHECK): -target spirv -capability abort

// Document the current reverse-mode autodiff behavior for abort() in a
// differentiable function.

[Differentiable]
func f(x : float) -> float
{
    if (x > 1.0e6f)
        abort("input too large: %f", x);
//CHECK:     ^ abort is not supported in reverse-mode automatic differentiation
//CHECK:     ^ 'abort' cannot currently be used in a function being reverse-differentiated.
    return x * x;
}

param outBuf : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var p = diffPair(2.0f, 0.0f);
    bwd_diff(f)(p, 1.0f);
    outBuf[0] = p.d;
}
