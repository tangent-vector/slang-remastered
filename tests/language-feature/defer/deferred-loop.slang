//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var i : int = 0;
    var j : int = 0;
    defer {
        defer outputBuffer[i++] = j*3+3;
        outputBuffer[i++] = 1;
        for (var k : int = 0; k < 6; ++k)
        {
            defer outputBuffer[i++] = k*3+2;

            if(k == j-4)
                continue;

            outputBuffer[i++] = k*3;

            if(k == j)
                break;

            outputBuffer[i++] = k*3+1;
        }
    }
    outputBuffer[i++] = j;
    j += 4;
}
