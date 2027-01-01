// Tests automatic synthesis of Differential type and method requirements.

//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct B : IDifferentiable
{
    var x : float;
}

func myFunc(d : DifferentialPair<B.Differential>) -> float
{
    return d.p.x + d.d.x;
}

func myFunc2(d : DifferentialPair<B>.Differential) -> float
{
    return d.p.x + d.d.x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var bd : B.Differential;
    bd.x = 1.0;
    outputBuffer[0] = myFunc(diffPair(bd, bd)) + myFunc2(diffPair(bd, bd));
}
