//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHK): -render-feature double

//CHK: 1

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // uint variant
    var d : double = double(dispatchThreadID.x);

    var high : uint;
    var low : uint;

    asuint(d, low, high);

    var r : double = asdouble(low, high);

    // uint2 variant
    var a : double = double(dispatchThreadID.x + 1);
    var b : double = double(dispatchThreadID.x + 2);

    var high2 : uint2;
    var low2 : uint2;

    asuint(a, low2.x, high2.x);
    asuint(b, low2.y, high2.y);

    var s : double2 = asdouble(low2, high2);

    // status
    outputBuffer[0] = (int(r) == 0)
        && (int(s.x) == 1)
        && (int(s.y) == 2);
}
