//TEST:COMPARE_COMPUTE(targets=all):
struct Context
{
    func genFunc<TGenType>(t : TGenType) -> int
    {
        var i : int = 0;
        while (true)
        {
            i++;
            if (i > 5) break;
        }
        return i;
    }
}
//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var c : Context;
    outputBuffer[dispatchThreadID.x] = c.genFunc<int>(5);
}