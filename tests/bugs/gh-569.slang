// gh-569.slang
//TEST:COMPARE_COMPUTE(targets=all):

// Test that correct scoping is used in generated HLSL/GLSL,
// even when dominator tree and structured control flow disagree.

func test(inVal : uint) -> uint
{
	var tmp : uint = inVal;
    for(;;)
    {
    	if(tmp < 4)
    	{
    		tmp++;
    	}
    	else
    	{
    		break;
    	}
    }
    return tmp + inVal;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name gBuffer
param gBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;

    var val : uint = tid;
    val = test(val);

    gBuffer[tid] = val;
}
