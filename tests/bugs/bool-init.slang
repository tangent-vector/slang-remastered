//TEST:COMPARE_COMPUTE(targets=all):

struct Thing
{
    var a : bool;
    var b : bool;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var thing : Thing = Thing();
    var index : int = int(dispatchThreadID.x);

    if (index % 3 != 0)
    {
        thing.a = (index & 1) != 0;
    }
    else
    {
        thing.b = (index & 2) != 0;
    }

    var v : int = (thing.a ? 2 : 0) + (thing.b ? 1: 0);

    outputBuffer[index] = v;
}