//TEST:COMPARE_COMPUTE(targets=all):-profile sm_5_0 -use-dxbc -output-using-type

// Test that we can specialize a generic method called through a dynamic interface.

interface IValue
{
    func getVal() -> float;
}

struct SimpleVal : IValue
{
    var val : float;
    func getVal() -> float { return val; }
}

[anyValueSize(16)]
interface IInterface
{
    associatedtype V : IValue;
    func run<let N : int>(arr : float[N]) -> V;
}

struct Add : IInterface
{
    var base : float;
    typealias V = SimpleVal;
    func run<let N : int>(arr : float[N]) -> V
    {
        var sum : float = base;
        for (var i : int = 0; i < N; i++)
            sum += arr[i];
        var rs : V;
        rs.val = sum;
        return rs;
    }
}

struct Mul : IInterface
{
    var base : float;
    typealias V = SimpleVal;
    func run<let N : int>(arr : float[N]) -> V
    {
        var sum : float = base;
        for (var i : int = 0; i < N; i++)
            sum *= arr[i];
         var rs : V;
        rs.val = sum;
        return rs;
    }
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:type_conformance Add:IInterface=1
//TEST_INPUT:type_conformance Mul:IInterface=2

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var obj = createDynamicObject<IInterface>(1, 1.0); // Add.
    var arr : float[3] = float[3](2, 3, 4);
    gOutputBuffer[0] = obj.run(arr).getVal();
}
