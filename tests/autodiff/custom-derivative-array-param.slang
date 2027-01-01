//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct NonDiff
{
    var a : float;
}

func getCode(x : uint2, v : out Array<float, 2>)
{
    for (var i : int = 0; i < 8; i++)
        v[i] = float(i);
}

[BackwardDerivativeOf(getCode)]
func getCode_bwd(x : uint2, dout : Array<float, 2>)
{
    outputBuffer[0] = dout[0];
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : float = 10.0;
    var inArray : float[2] = float[2](1, 2);
    __bwd_diff(getCode)(uint2(1,2), inArray);
}