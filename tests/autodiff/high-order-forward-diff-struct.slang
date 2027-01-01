//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct MyStruct : IDifferentiable
{
    var x : float;
    var i : uint;

    [ForwardDifferentiable]
    init(x : float, i : uint)
    {
        this.x = x;
        this.i = i;
    }
}

[ForwardDifferentiable]
func mySqr(s : MyStruct) -> float
{
    if (s.i >= 1)
        return s.x * s.x;
    else
        return 0.0f;
}

[ForwardDifferentiable]
func f(x : float) -> float
{
    var ms : MyStruct = MyStruct(x * x, 1);
    return mySqr(ms);
}

[ForwardDifferentiable]
func df(x : float) -> float
{
    return __fwd_diff(f)(DifferentialPair<float>(x, 1.0)).d;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Given f(x) = x^4,
    // f''(x) = 12 * x^2
    // Expect f''(4) = 192
    outputBuffer[0] = __fwd_diff(df)(DifferentialPair<float>(4.0, 1.0)).d;
}

