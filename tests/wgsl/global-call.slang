//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[3 7 8 10], stride=4):name=inputBuffer
param inputBuffer : RWStructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

func f(a : uint) -> uint
{
    return a*inputBuffer[0];
}

@Strand var b : uint = f(2);

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    outputBuffer[0] = b;
}