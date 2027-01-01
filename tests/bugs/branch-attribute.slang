//TEST:SIMPLE(filecheck=SPIRV): -target spirv

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// HLSL: [branch]
// HLSL: [flatten]
// SPIRV: OpSelectionMerge {{.*}} DontFlatten
// SPIRV: OpSelectionMerge {{.*}} Flatten

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var idx : int = dispatchThreadID.x;
    
    var v : int = idx;
    
    [branch]
    if (idx != 0)
    {
        ++v;
    }
    
    [flatten]
    if (idx > 2)
    {
        v += v;
    }

	outputBuffer[dispatchThreadID.x] = v;
}