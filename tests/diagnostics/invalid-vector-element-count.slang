//TEST:SIMPLE(diag=CHECK): -stage compute -entry computeMain -target spirv

param bufferIn1 : RWStructuredBuffer<vector<float, 8>>;
param bufferIn2 : RWStructuredBuffer<vector<float, 0>>;
param resultOut : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(32,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    var index : uint = threadId.x;
    resultOut[index] = bufferIn1[index][0] + bufferIn2[index][0];
//CHECK:                        ^ invalid vector element count
//CHECK:                        ^ vector has invalid element count '8', valid values are between '1' and '4' inclusive
}
