// matrix-swizzle.slang

//TEST:COMPARE_COMPUTE(targets=all):

// Test that matrix swizzle works correctly
// Matrix swizzles can either be one or zero indexed
// Reference: https://docs.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-per-component-math

func test(val : int) -> int
{
    var worldMatrix : float2x2 = float2x2(val + 0, val + 1, val + 2, val + 3);
    var tempVector1 : float2;
    var tempVector2 : float2;

    // TODO: make left-hand side matrix swizzles work
    tempVector1 = worldMatrix._m00_m11;
    tempVector2 = worldMatrix._12_21;

    // return tempMatrix[0][0] + tempMatrix[0][1] = val + 0 + val + 1
    return int(tempVector1.x + tempVector2.x);
}


//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test(inVal);
    outputBuffer[tid] = outVal;
}
