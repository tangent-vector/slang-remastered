//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

func sum<T:IFloat>(array : IArray<T>) -> T
{
    var result : T = T(0);
    for (var i : int = 0; i < array.getCount(); i++)
    {
        result = result + array[i];
    }
    return result;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var arr : float[3] = float[3](1.0, 2.0, 3.0);
    var v : float4 = float4(1.0, 2.0, 3.0, 4.0);
    var m : float2x2 = float2x2(1.0, 2.0, 3.0, 4.0);
    outputBuffer[0] = sum(arr);
    outputBuffer[1] = sum(v);
    outputBuffer[2] = sum(sum(m));
    // CHECK: 6.0
    // CHECK: 10.0
    // CHECK: 10.0
}
