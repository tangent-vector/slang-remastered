// Test reading parameter block from a member function.

//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<int>;

struct MyParameters
{
    var x : int;
    var y : int;
    var buffer1 : StructuredBuffer<float>;

    var buffer : RWStructuredBuffer<uint3>;
    func calc() -> int
    {
        buffer[0].x = 3;
        return x + y + buffer[0].x;
    }
}

//TEST_INPUT: set gObj = new MyParameters{2, 3, new StructuredBuffer<float>{0.0}, new RWStructuredBuffer<uint3>{{0,0,0}}}
param gObj : ParameterBlock<MyParameters>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var result : float = 0.0;
    gOutputBuffer[dispatchThreadID.x] = gObj.calc();
}
