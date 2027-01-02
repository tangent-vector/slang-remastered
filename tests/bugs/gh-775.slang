// gh-775.slang
//TEST:COMPARE_COMPUTE(targets=all):

func test(inVal : int) -> int
{
    var identity : float4x4 = float4x4(1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1);

    var v : float4 = float4(float(inVal), float(inVal+1), float(inVal+2), float(inVal+3));

    v = mul(identity, v);

    return int(dot(v, float4(1, 16, 256, 4096)));
}

//TEST_INPUT:ubuffer(data=[9 9 9 9], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var inVal : int = int(tid);
	var outVal : int = test(inVal);

	outputBuffer[tid] = outVal;
}