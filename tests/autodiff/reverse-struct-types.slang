
//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct A : IDifferentiable
{
    var x : float;
    var y : float;
}

typealias dpA = DifferentialPair<A>;

[BackwardDifferentiable]
func f(a : A) -> A
{
    var aout : A;
    aout.y = 2 * a.x;
    aout.x = 5 * a.x;

    return aout;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var a : A = A(1.0, 2.0);
        var azero : A.Differential = A.Differential(0.0, 0.0);

        var dpa : dpA = dpA(a, azero);

        var dout : A.Differential = A.Differential(1.0, 1.0);

        __bwd_diff(f)(dpa, dout);
        outputBuffer[0] = dpa.d.x; // Expect: 7
        outputBuffer[1] = dpa.d.y; // Expect: 0
    }
}
