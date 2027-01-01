//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

@Strand var g_values : uint[2] = uint[2](0, 1);

[shader("compute")]
[numthreads(2, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	outputBuffer[tid] = g_values[tid];
    // BUF: 0
    // BUF: 1
}
