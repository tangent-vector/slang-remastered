//TEST:COMPARE_COMPUTE(targets=all):

[Specialize]
interface IAssoc
{
    func getInner() -> int;
}

interface IFoo
{
    associatedtype Assoc : IAssoc;
    func getValue() -> Assoc;
}

struct Impl : IFoo
{
    struct Assoc : IAssoc { func getInner() -> int { return 1; } }
    func getValue() -> Assoc { var r : Assoc; return r; }
}

struct GenType<T : IFoo> : IDefaultInitializable
{
    var obj : T;
    func doThing() -> int
    {
        var soc : IAssoc = obj.getValue(); // "boxing" into an existential

        // a specialized version of this function should call specialized method instead of going through dynamic dispatch.
        return soc.getInner();
    }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var val : GenType<Impl>;
    gOutputBuffer[tid] = val.doThing();
}
