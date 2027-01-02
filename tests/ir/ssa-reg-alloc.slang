//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

func test1(p : uint) -> int
{
    var a : int; var b : int;
    if (p > 1)
    {
        a = 1;
        b = 2;
    }
    else
    {
        a = 2;
        b = 3;
    }
    // b is not used and should not interfere the result of a.
    return a;
}

func test2(p : uint) -> int
{
    var a : int; var b : int;
    if (p > 1)
    {
        a = 1;
        b = 2;
    }
    else
    {
        a = 2;
        b = 3;
    }
    // a is not used and should not interfere the result of b.
    return b;
}

func test3(p : uint) -> int
{
    var a : int = 1;
    var b : int = 5;

    if (p > 0) a = 2;
    if (p > 0) b = 3;

    // a and b are now register allocated.
    // The first block of the loop will have IRParams in the form of (a, b)
    for (var i : int = 0; uint(i) <= p + 2; i++)
    {
        let tmp = a;
        a = b;
        b = tmp;
        // The branch back to the loop header will have phi args: (b, a)
        // Phi-elmination must handle this case of concurrent assignment correctly.
    }
    return a - b; // should be 4 when p == 0.
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let rs1 = test1(dispatchThreadID.x) + test2(dispatchThreadID.x);
    outputBuffer[0] = uint(rs1);
    outputBuffer[1] = uint(test3(0));
}
