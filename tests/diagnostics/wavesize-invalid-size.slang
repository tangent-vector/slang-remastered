//TEST:SIMPLE(diag=CHECK): -target spirv -stage compute -entry computeMain

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// Print an error when the numLanes is an invalid value for WaveSize.
// The value has to be a power of 2 between 4 and 128, inclusive.
// In other words, the set: [4, 8, 16, 32, 64, 128].

// "5" is an invalid value for WaveSize
[shader("compute")]
[WaveSize(5)]
/*CHECK:
 ^^^^^^^^ invalid 'WaveSize' value
 ^^^^^^^^ expected a power of 2 between 4 and 128, inclusive, in 'WaveSize' attribute, got '5'
*/
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
	var tid : int = dispatchThreadID.x;
	outputBuffer[tid] = tid;
}
