
//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct A : IDifferentiable
{
    var x : float;
    var y : float;
}

[BackwardDifferentiable]
func f(a : A) -> A
{
    // Read/writes to local struct variables won't be SSA'd out by default.
    // The backward diff preparation pass will kick in to create temp vars for them.
    var aout : A;
    aout.y = 2 * a.x;
    aout.y = aout.y + 2 * a.x;
    aout.x = aout.y + 5 * a.x;

    // The result should be equivalent to:
    /*
    A aout;
    var tmp = 2 * a.x;
    tmp = tmp + 2 * a.x;
    aout.y = tmp;
    aout.x = tmp + 5 * a.x;
    */
    return aout;

}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : A = A(1.0, 2.0);

    var dpa = diffPair(a);

    var dout : A.Differential = A.Differential(1.0, 1.0);

    __bwd_diff(f)(dpa, dout);
    outputBuffer[0] = dpa.d.x; // Expect: 13
    outputBuffer[1] = dpa.d.y; // Expect: 0
}
