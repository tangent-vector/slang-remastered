//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

enum E { A=100, B, C }

interface IFoo
{
    func doSomething<T>(v : T, e : E) -> int;

}

//TEST_INPUT: type_conformance FooImpl:IFoo = 1
struct FooImpl : IFoo
{
    func doSomething<T>(v : T, e : E) -> int
    {
        return int(e);
    }
}
func helper<T>(obj : IFoo, v : T, e : E) -> int
{
    return obj.doSomething(v, e);
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride = 4)
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    var obj = createDynamicObject<IFoo>(id, 0);
    var rs : int = helper(obj, 42, E.A);
    outputBuffer[0] = rs;
    // CHECK: 100
}
