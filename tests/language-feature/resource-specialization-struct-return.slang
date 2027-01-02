//TEST:SIMPLE(filecheck=CHECK_DXIL):-target spirv -entry computeMain -profile cs_6_2
//CHECK_DXIL: computeMain

// This test demonstrates returning struct with resource.

param g_t : RWTexture1D<int>;
param outputBuffer : RWStructuredBuffer<int>;

struct Thing
{
    var a : int;
    var t : RWTexture1D<int>;
}

func makeThing() -> Thing
{
 	var t : Thing;
    t.a = 10;
    t.t = g_t;
    return t;
}

[shader("compute")]
[numthreads(4, 4, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x : int = int(dispatchThreadID.x);
    var thing : Thing = makeThing();
    outputBuffer[dispatchThreadID.x] = x + thing.t.Load(1); 
}