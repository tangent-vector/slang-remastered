//TEST:SIMPLE(filecheck=SPV): -stage compute -entry computeMain -target spirv -g2

// This test verifies that StructuredBuffer debug info does not name its array member, which is
// what's expected by debuggers when resolving StructuredBuffer accesses e.g.,
// ssbo[n] -> ssbo.__member0[n] .

struct SSBOData
{
    var positionShift : float3;
    var colorShift : float3;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=32):name=ssbo
param ssbo : StructuredBuffer<SSBOData>;

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

// SPV: OpString "__member0"
// SPV: OpMemberName %RWStructuredBuffer 0
// SPV: OpMemberName %StructuredBuffer 0

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    outputBuffer[0] = ssbo[0].positionShift.x;
}
