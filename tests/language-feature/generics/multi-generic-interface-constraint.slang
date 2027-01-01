//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IFoo<T : __BuiltinFloatingPointType>
{
    func requirement(v1 : T) -> bool;
}

struct Bar<T : __BuiltinFloatingPointType, A : IFoo<T>, B : IFoo<T>>
{
    [Differentiable]
    func doThing(a : T) -> T
    {
        return a * T(2.0);
    }
}

struct Foo : IFoo<float>
{
    func requirement(v : float) -> bool
    {
        return v > 0.5;
    }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var obj : Bar<float, Foo, Foo>;
    outputBuffer[tid] = obj.doThing(2.0f);
    // CHECK: 4
}
