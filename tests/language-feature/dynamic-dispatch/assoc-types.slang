//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface ICalculation
{
    associatedtype Data;
    func calc(d : Data, x : float) -> float;
    func make(q : float) -> Data;
}

struct A : ICalculation
{
    typealias Data = float;
    func calc(d : Data, x : float) -> float { return d * x * x; }
    func make(q : float) -> Data { return q; }
}

struct BData
{
    var x : float;
    var y : float;
}

struct B : ICalculation
{
    typealias Data = BData;
    func calc(d : Data, x : float) -> float { return d.x * x * x + d.y; }
    func make(q : float) -> Data { return Data(q, q); }
}

struct C : ICalculation
{
    typealias Data = float;
    func calc(d : Data, x : float) -> float { return d * x; }
    func make(q : float) -> Data { return q; }
}

func factoryAB(id : uint, x : float) -> ICalculation
{
    if (id == 0)
        return A();
    else
        return B();
}

func f(id : uint, x : float) -> float
{
    let obj = factoryAB(id, x);
    var d : obj.Data = obj.make(x);
    return obj.calc(d, x);
    // REPORT: note[E50102]: generated dynamic dispatch code
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = f(0, 1); // CHECK: 1.0
    outputBuffer[1] = f(1, 1); // CHECK: 2.0
}