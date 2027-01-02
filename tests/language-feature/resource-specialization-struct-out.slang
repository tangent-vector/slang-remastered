//TEST:SIMPLE(filecheck=CHECK_DXIL):-target spirv -entry computeMain -profile cs_6_2
//CHECK_DXIL: computeMain

// This test demonstrates out parameter with a struct & resource type.
    
param g_t : RWTexture1D<int>;

param outputBuffer : RWStructuredBuffer<int>;

struct Thing
{
    var a : int;
    var t : RWTexture1D<int>;
}

func setThing(t : out Thing)
{
    t.a = 10;
    t.t = g_t;
}

[shader("compute")]
[numthreads(4, 4, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x : int = int(dispatchThreadID.x);
   
    var thing : Thing;
    setThing(thing);
        
    outputBuffer[dispatchThreadID.x] = x + thing.t.Load(1); 
}
