//TEST:COMPARE_COMPUTE(targets=all): -output-using-type

struct S
{
    var data : int4;
    subscript(x : int, y : int) -> int
    {
        [__unsafeForceInlineEarly] get { return data[y * 2 + x]; }
        [__unsafeForceInlineEarly] set { data[y * 2 + x] = newValue;}
    }
}

func test() -> int
{
    var s : S = S();
    s[1, 0] = 1;
    s[1, 1] = 2;
    let b = s[1, 0] + s[1, 1];
    return b;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    outputBuffer[tid] = test();
}
