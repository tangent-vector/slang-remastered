//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

//CHK: note: checkpointing context of 24 bytes associated with function: 'test_simple_loop'
[Differentiable]
func test_simple_loop(y : float) -> float
{
    //CHK: note: 20 bytes (FixedArray<float, 5> ) used to checkpoint the following item:
    var t : float = y;

    //CHK: note: 4 bytes (int32_t) used for a loop counter here:
    for (var i : int = 0; i < 3; i++)
    {
        t = t * t;
    }

    return t;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_simple_loop)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 8.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_simple_loop)(dpa, 1.0f);
        outputBuffer[1] = dpa.d; // Expect: 0.0131072
    }
}

//CHK-NOT: note