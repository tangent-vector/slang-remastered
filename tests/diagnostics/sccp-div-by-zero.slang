//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -entry computeMain -profile cs_5_0 -target spirv
param outputBuffer : RWStructuredBuffer<uint>;

// CHECK: divide by zero
func check<let b : bool>() -> uint
{
    return 1 / int(b);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

    var a : uint = check<false>();
    var b : uint = check<true>();

	outputBuffer[tid] = a + b;
}