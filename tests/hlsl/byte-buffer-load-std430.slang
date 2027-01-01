//TEST:COMPARE_COMPUTE(targets=all):-output-using-type -xslang -fvk-use-gl-layout

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:set inBuffer = ubuffer(data=[1.0 2.0 3.0 4.0 5.0 6.0 7.0 8.0], stride=4)
param inBuffer : RWByteAddressBuffer;

struct MyStruct
{
    var v0 : float;
    var v1 : float2;
    var v2 : float2;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var v = inBuffer.Load<MyStruct>(0);
    var g = inBuffer.Load<float4>(4);
    outputBuffer[dispatchThreadID.x] = v.v2.x + v.v1.x + g.x; // expect 10.0
}
