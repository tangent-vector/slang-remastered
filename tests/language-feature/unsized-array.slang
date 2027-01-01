//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func g(arr : int[]) -> int
{
    var tmp : int[] = arr;
    return tmp.getCount();
}

func test(arr : int[]) -> int
{
    return arr[0] + g(arr);
}

func test2<T>(arr : inout T[]) -> int
{
    unmodified(arr);
    return arr.getCount();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var arr : int[3] = int[3](1, 2, 3);

    // CHECK: 4
    outputBuffer[0] = test(arr);

    // CHECK: 3
    outputBuffer[1] = test2(arr);

    var arr2 : int[2] = int[2](1, 2);

    // CHECK: 3
    outputBuffer[2] = test(arr2);

    // CHECK: 2
    outputBuffer[3] = test2(arr2);

}
