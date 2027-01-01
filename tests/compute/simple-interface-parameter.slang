//TEST:COMPARE_COMPUTE(targets=all):

interface IGetter
{
    func get(x : int) -> int;
}

//TEST_INPUT:set gOutputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param gOutputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT: globalSpecializationArg MyGetter
//TEST_INPUT: set gGetter = new MyGetter{}
param gGetter : IGetter;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    gOutputBuffer[dispatchThreadID.x] = gGetter.get(dispatchThreadID.x);
}

struct MyGetter : IGetter
{
    func get(x : int) -> int
    {
        return x + 1;
    }
}
