//TEST:COMPARE_COMPUTE(targets=all):

// This is a basic test for Slang compute shader.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

interface IInterface
{
    associatedtype T;
    func getT() -> T;
    [mutating]
    func setT(val : T);
}
interface IEmptyS
{
    func emptyFunc() -> float;
}
struct EmptyS : IEmptyS
{
    func emptyFunc() -> float {return 0.0;}
}

struct Empty<TT : IEmptyS> : IInterface
{
    typealias T = TT;
    var value : TT = TT();
    var a : float = 0;
    func getT() -> TT
    {
        return value;
    }
    [mutating]
    func setT(val : TT)
    {
        value = val;
        a = value.emptyFunc();
    }
}

func test<Obj : IInterface>(obj : Obj)
{
    var obj : Obj = obj;
    var v : Obj.T = obj.getT();
    obj.setT(v);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var obj : Empty<EmptyS> = Empty<EmptyS>();
    test(obj);
    outputBuffer[dispatchThreadID.x] = dispatchThreadID.x;
}
