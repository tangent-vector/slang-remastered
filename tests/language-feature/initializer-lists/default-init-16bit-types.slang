// simple-namespace.slang

//TEST:COMPARE_COMPUTE(targets=all):-render-feature int16

// Test that default initialization works with 16-bit types under Vulkan.

struct S
{
    var a : int;
    var b : int16_t;
    var c : float16_t;
    var d : int;
}

func test(val : int) -> int
{
    var s : S = S();
    s.a += val;
    s.b += int16_t(val*16);
    s.c += float16_t(val*16*16);
    s.d += val*16*16*16;
    return s.a + s.b + int(s.c) + s.d;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test(inVal);
    outputBuffer[tid] = outVal;
}
