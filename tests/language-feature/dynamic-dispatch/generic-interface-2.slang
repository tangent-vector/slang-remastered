//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IData<T : IFloat>
{
    func getNorm2() -> T;
}

interface ICalculation<T : IFloat>
{
    associatedtype Data : IData<T>;
    func calc(d : Data, x : T) -> T;
    func make(q : T) -> Data;
}

struct AData<T : IFloat> : IData<T>
{
    var x : T;

    func getNorm2() -> T { return x * x; }
}

struct A<T : IFloat> : ICalculation<T>
{
    typealias Data = AData<T>;
    func calc(d : Data, x : T) -> T { return d.getNorm2() * x * x; }
    func make(q : T) -> Data { return Data(q); }
}

struct BData<T : IFloat> : IData<T>
{
    var x : T;
    var y : T;

    func getNorm2() -> T { return x * x + y * y; }
}

struct B<T : IFloat> : ICalculation<T>
{
    typealias Data = BData<T>;
    func calc(d : Data, x : T) -> T { return d.x * x * x + d.y; }
    func make(q : T) -> Data { return Data(q, q); }
}

func factoryAB<T : IFloat>(id : uint, x : T) -> ICalculation<T>
{
    if (id == 0)
        return A<T>();
    else
        return B<T>();
}

func f(id : uint, x : float) -> float
{
    let obj = factoryAB(id, x);
    var d : obj.Data = obj.make(x);
    return obj.calc(d, x) + d.getNorm2();
    // REPORT: note[E50102]: generated dynamic dispatch code
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = f(0, 3); // CHECK: 90
    outputBuffer[1] = f(1, 3); // CHECK: 48
}