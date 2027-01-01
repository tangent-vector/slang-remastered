//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

//CHK-DAG: note: checkpointing context of 20 bytes associated with: 'test_loop_with_continue'
[BackwardDifferentiable]
func test_loop_with_continue(y : float) -> float
{
    //CHK-DAG: 20 bytes (FixedArray<float, 5> )
    var t : float = y;

    for (var i : int = 0; i < 3; i++)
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

//CHK-NOT: tests/autodiff/reverse-continue-loop.slang({{[0-9]+}}): note: