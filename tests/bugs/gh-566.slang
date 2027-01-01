// legalize-struct-init.slang

//TEST:COMPARE_COMPUTE(targets=all):
//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
//TEST_INPUT:ubuffer(data=[4 3 2 1], stride=4):name inputBuffer


param outputBuffer : RWStructuredBuffer<uint>;
param inputBuffer : RWStructuredBuffer<uint>;

struct Helper
{
    var o : RWStructuredBuffer<uint>;
    var i : RWStructuredBuffer<uint>;
    var t : uint;
}

func test(h : Helper)
{
    h.o[h.t] = h.i[h.t] * 16 + h.t;
}

func test(t : uint)
{
    var h : Helper = Helper(outputBuffer, inputBuffer, t);
    test(h);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    test(tid);
}
