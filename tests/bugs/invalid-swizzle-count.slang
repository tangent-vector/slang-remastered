//TEST:SIMPLE(diag=CHECK): -target spirv -stage compute -entry computeMain
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain( [SystemValue("DispatchThreadID")] dispatchThreadID : uint2 )
{
    var vecVal : float4 = float4(0);
    outputBuffer[0] = vecVal.xxtyxx;
//CHECK:                     ^^^^^^ member not found
//CHECK:                     ^^^^^^ 'xxtyxx' is not a member of 'vector<float,4>'.
}
