//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IFoo<let n: uint>
{
    static func sum(arr : int[n]) -> int;
}

struct MyType<let n:uint> : IFoo<n>
{
    static func sum(arr : int[n]) -> int
    {
        var rs : int = 0;
        for (var i : int = 0; i < n; i++)
            rs += arr[i];
        return rs;
    }
}

func test<let n:uint>(foo : IFoo<n>) -> int
{
    var arr : int[n];
    for (var i : int = 0; i < n; i++)
        arr[i] = i;
    return foo.sum(arr);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var t : MyType<3>;
    test(t);
    // CHECK: 3
    outputBuffer[0] = test(t);

    var arr : int[3] = int[3](1,2,3);
    // CHECK: 3
    outputBuffer[1] = MyType<3>.sum(arr);
}
