//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

/* Tests purpose is to confirm that use of `= {}` initialization
works with a generic */

struct Check<T>
{
    // T is not default initialize type, because it's a generic type parameter.
    // Therefore, when we synthesize the contructor, we won't create a default value
    // for it.
    // __init(T v);
    var v : T;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index : int = int(dispatchThreadID.x);

    var v : Check<float> = Check<float>(0);

    outputBuffer[index] = index + int(v.v);
}

