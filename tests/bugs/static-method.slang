// static-method.slang

//TEST:COMPARE_COMPUTE(targets=all):

struct S
{
    static func doThing(x : inout int, y : int)
    {
        x += y;
    }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func test(t : int) -> int
{
    var t : int = t;
    S.doThing(t, 0x10);

    (S.doThing(t, 0x200));

    (S.doThing)(t, 0x4000);

    return t;
}

[shader("compute")]
[numthreads(4)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var val : int = tid.x;
    val = test(val);
    outputBuffer[tid.x] = val;
}
