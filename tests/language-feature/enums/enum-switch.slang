//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

enum E : uint32_t
{
    A,
    B,
    C
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[NumThreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] i : int)
{
    var e : E = E(i);
    switch (e)
    {
    case E.A:
        outputBuffer[0] = 1;
        break;
    case E.B:
        outputBuffer[0] = 2;
        break;
    case E.C:
        outputBuffer[0] = 3;
        break;
    }
    // CHECK: 1
}