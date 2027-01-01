//TEST:SIMPLE(diag=CHECK,exit-code=0): -target spirv -stage compute -entry computeMain

func foo(x : float) -> float
{
    return x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    __apply(foo);
/*CHECK:
    ^^^^^^^ __apply is experimental and requires '-experimental-feature'
    ^^^^^^^ __apply expressions are rejected unless '-experimental-feature' is enabled.
*/
}
