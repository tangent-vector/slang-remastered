//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

struct P
{
    var terminated : bool;
    func isTerminated() -> bool { return terminated; }
    func isHit() -> bool { return !terminated; }
}

[BackwardDifferentiable]
func test_simple_while(y : float) -> float
{
    var t : float = y;
    var p : P;
    p.terminated = false;
    var i : int = 2;

    [MaxIters(3)]
    while (!p.isTerminated())
    {
        i++;
        if (p.isHit())
        {
            if (p.isTerminated()) break;
            t = t * t;
            p.terminated = (i < 5);
        }
        else
        {
            t = t + 1.0;
        }
    }

    return t;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_simple_while)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 8.0
    }
}
