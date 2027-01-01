// scope.slang
//TEST:COMPARE_COMPUTE(targets=all):

// Confirm that scoping on enums and types works

struct Thing
{
    var a : int;
    static func make(v : int) -> Thing
    {
        var thing : Thing;
        thing.a = v;
        return thing;
    }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;

    var thing : Thing = Thing.make(tid);

    outputBuffer[tid] = thing.a;
}
