// Test that the same generic type specialization does not get emitted as different types in target code.

//TEST:COMPARE_COMPUTE(targets=all):

struct MyGeneric<let addOne: bool>
{
    var value : int;

    [mutating]
    func load(buffer : RWStructuredBuffer<MyGeneric<addOne>>)
    {
        var m = buffer.Load(0);
        if (addOne)
            value = m.value + 1;
        else
            value = m.value;
    }
}

//TEST_INPUT:set myBuffer = ubuffer(data=[1],stride=4)
param myBuffer : RWStructuredBuffer<MyGeneric<true>>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var obj : MyGeneric<true>;
    obj.load(myBuffer);
    outputBuffer[dispatchThreadID.x] = obj.value;
}
