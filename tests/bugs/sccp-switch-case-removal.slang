//TEST:COMPARE_COMPUTE(targets=vk):

//TEST_INPUT:ubuffer(data=[9 9 9 9], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

@Compile let kConstant : uint = 5;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x : float = 1.0;
    switch(kConstant)
    {
    case 5:
        var tid : int = int(dispatchThreadID.x);
	    outputBuffer[tid] = 0;
        break;
    case 1:
        ddx(x); // this should trigger glslang error if it doesn't get eliminated by sccp.
        break;
    default:
        ddy(x); // this should trigger glslang error if it doesn't get eliminated by sccp.
        break;
    }
}