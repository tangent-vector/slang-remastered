//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

enum MyEnum { A, B, C }

[BackwardDerivative(mDiff)]
func m<let M : MyEnum>(x : float) -> float
{
    switch (M)
    {
        case MyEnum.A:
            return x * x;
        case MyEnum.B:
            return x;
        case MyEnum.C:
            return 3 * x;
        default:
            return 0;
    }
}

func mDiff<let M : MyEnum>(x : inout DifferentialPair<float>, dResult : float)
{
    switch (M)
    {
        case MyEnum.A:
            updateDiff(x, 2 * dResult * x.p);
            break;
        case MyEnum.B:
            updateDiff(x, dResult);
            break;
        case MyEnum.C:
            updateDiff(x, 3 * dResult);
            break;
        default:
            updateDiff(x, 0);
            break;
    }
}

[Differentiable]
func test(x : float) -> float
{
    return m<MyEnum.A>(x);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a = diffPair(3.0);
    __bwd_diff(test)(a, 1.0);
    outputBuffer[dispatchThreadID.x] = a.d;
    // CHECK: 6.0
}
