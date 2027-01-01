//TEST:SIMPLE(diag=CHECK): -target spirv -stage compute -entry computeMain -experimental-feature

func foo(x : float) -> float
{
    return x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    let f = __apply(foo);
//CHECK:    ^^^^^^^ __apply must be invoked directly
//CHECK:    ^^^^^^^ __apply expressions must be invoked directly so they can resolve to apply_bwd.
}
