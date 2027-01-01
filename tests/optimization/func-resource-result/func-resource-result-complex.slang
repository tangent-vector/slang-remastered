// func-resource-result-simple.slang

//TEST:COMPARE_COMPUTE(targets=all):
// Not supported in WGSL: Arrays of textures or buffers
// Not supported in LLVM: Textures

// Test that a function that returns a resource type can be
// compiled for targets that don't natively support resource
// return values.

//TEST_INPUT:set textures=[Texture2D(size=4, content = zero), Texture2D(size=4, content = one)]
param textures : Texture2D[2];

//TEST_INPUT:set sampler=Sampler
param sampler : SamplerState;

func getTex(index : int) -> Texture2D
{
    var result : Texture2D;
    // Note: `index` here will need to be a compile time constant in order to generate
    // valid GLSL. If constant folding and function inlining are all done correctly
    // we should be able to compile this.
    if (index == 0)
        result = textures[1];
    else
        result = textures[0];
    return result;
}

func test(val : int) -> int
{
    // Make sure index is a compile-time constant.
	return getTex(int(0.0) + 1*2 < 5 ? 0 : 1).SampleLevel(sampler, float2(0,0), 0).x == 0.0 ? 0 : 1;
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
