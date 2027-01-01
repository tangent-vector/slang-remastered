//TEST:COMPARE_COMPUTE(targets=all):
// Not supported in WGSL: Arrays of textures or buffers

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
//TEST_INPUT:ubuffer(data=[0 2 3 3]):name=s[0].a
//TEST_INPUT:ubuffer(data=[4 5 6 7]):name=s[1].a
//TEST_INPUT:ubuffer(data=[8 9 10 11]):name=s[0].b
//TEST_INPUT:ubuffer(data=[12 13 14 15]):name=s[1].b

param outputBuffer : RWStructuredBuffer<int>;

struct S
{
	var a : RWByteAddressBuffer;
	var b : RWByteAddressBuffer;
}
param s : S[2];

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var i : int = dispatchThreadID.x;

    var val : int = int(
          s[0].a.Load(i * 4)
        + s[1].a.Load(i * 4)*16
        + s[0].b.Load(i * 4)*256
        + s[1].b.Load(i * 4)*4096);

    outputBuffer[i] = val;
}
