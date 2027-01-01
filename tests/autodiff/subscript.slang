//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHK): -output-using-type

interface ITest
{
    subscript(i : int) -> float
    {
        [BackwardDifferentiable] get;
    }
}
struct Test : ITest
{
    subscript(i : int) -> float
    {
        [BackwardDifferentiable] get { return 5.0f * i; }
    }
}

[Differentiable]
func test(arg : ITest) -> float
{
    return arg[1];
}

//TEST_INPUT:set output = out ubuffer(data=[0 0 0 0], stride=4)
param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var t : Test = Test();
    output[0] = test(t);
    // CHK: 5.0
}
