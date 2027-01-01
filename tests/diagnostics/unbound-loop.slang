//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -entry computeMain -target spirv -profile cs_6_5


param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

// CHECK: function 'test_loop_with_continue' never returns
[BackwardDifferentiable]
func test_loop_with_continue(y : float) -> float
{
    var t : float = y;

    // OOPS! No `++i`!
    for (var i : int = 0; i < 3;)
    {
        if (t > 4.0)
            continue;

        t = t * t;
    }

    return t;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(2.0, 0.0);

        __bwd_diff(test_loop_with_continue)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 32.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_loop_with_continue)(dpa, 1.0f);
        outputBuffer[1] = dpa.d; // Expect: 0.0131072
    }
}