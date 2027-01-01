//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IEqlTestable<T>
{
    func testEql(v1 : T) -> bool;
}

func test<T>(v0 : IEqlTestable<T>, v1 : T) -> bool
{
    return v0.testEql(v1);
}

struct MyType : IEqlTestable<MyType>
{
    var val : int;
    func testEql(v1 : MyType) -> bool
    {
        return val == v1.val;
    }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(2, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var obj1 : MyType; var obj2 : MyType;
    obj1.val = tid;
    obj2.val = 1;
    let result = test(obj1, obj2);
    outputBuffer[tid] = result ? 1 : 0;
    // CHECK: 0
    // CHECK: 1
}
