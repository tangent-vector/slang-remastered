//TEST:COMPARE_COMPUTE(targets=all):

// Confirm that a struct type defined in a generic parent works

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct SubType<T>
{
    var x : T;
}

struct GenStruct<T>
{
    typealias SubTypeT = SubType<T>;
    func getVal(v : SubTypeT) -> T
    {
        return v.x;
    }
}

func test(val : float) -> float
{
    var sb : GenStruct<float>.SubTypeT;
    sb.x = val;
    var obj : GenStruct<float>;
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
