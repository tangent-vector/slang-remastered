//TEST:COMPARE_COMPUTE(targets=all):

// Confirm that a struct type defined in a generic parent works

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct GenStruct<T>
{
    struct SubType
    {
        var x : T;
    }
    func getVal(v : SubType) -> T
    {
        return v.x;
    }
}

func test<T>(val : T) -> T
{
    var sb : GenStruct<T>.SubType;
    sb.x = val;
    var obj : GenStruct<T>;
    return obj.getVal(sb);
}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var inVal : float = float(tid);
    var outVal : float = test(inVal);
    outputBuffer[tid] = outVal.x;
}
