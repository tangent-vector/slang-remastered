//TEST:COMPARE_COMPUTE(targets=all):
//DISABLE_TEST:COMPARE_COMPUTE_EX:-vk -compute -shaderobj
// Not supported in WGSL: Arrays of textures or buffers
// Not supported on LLVM: textures

// Note: can't actually test this on Vulkan right now because
// the support in render-test isn't good enough.

// Confirm that we can handle arrays of resources
// being passed to a function.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name gBuffer
param gBuffer : RWStructuredBuffer<int>;

//TEST_INPUT: Texture2D(size=4, content=one):name gTextures[0]
//TEST_INPUT: Texture2D(size=4, content=one):name gTextures[1]
param gTextures : Texture2D[2];

func broken(t : Texture2D[2]) -> float
{
    return t[0].Load(int3(0)).x + t[1].Load(int3(0)).x;
}

func test(val : int) -> int
{
    return val*int(broken(gTextures));
}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var val : int = int(tid);
    val = test(val);
    gBuffer[tid] = val;
}
