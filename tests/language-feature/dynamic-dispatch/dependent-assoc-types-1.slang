//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface ISerializer<T>
{
    static func serialize(data : T, buffer : RWStructuredBuffer<float>);
    static func deserialize(buffer : RWStructuredBuffer<float>) -> T;
}

interface ICalculation
{
    associatedtype Data;
    associatedtype DataSerializer : ISerializer<Data>;
    func calc(d : Data, x : float) -> float;
    func make(q : float) -> Data;
}

struct StandardSerializer<T : __BuiltinFloatingPointType> : ISerializer<T>
{
    static func serialize(data : T, buffer : RWStructuredBuffer<float>)
    {
        // Note: just for testing.. don't ever serialize this way
        buffer[0] = __realCast<float>(data);
    }

    static func deserialize(buffer : RWStructuredBuffer<float>) -> T
    {
        return __realCast<T>(buffer[0]);
    }
}

struct A : ICalculation
{
    typealias Data = float;
    typealias DataSerializer = StandardSerializer<float>;
    func calc(d : Data, x : float) -> float { return d * x * x; }
    func make(q : float) -> Data { return q; }
}

struct BData
{
    var x : float;
    var y : float;
}

struct BDataSerializer : ISerializer<BData>
{
    static func serialize(data : BData, buffer : RWStructuredBuffer<float>)
    {
        buffer[0] = data.x;
        buffer[1] = data.y;
    }

    static func deserialize(buffer : RWStructuredBuffer<float>) -> BData
    {
        return BData(buffer[0], buffer[1]);
    }
}

struct B : ICalculation
{
    typealias Data = BData;
    typealias DataSerializer = BDataSerializer;
    func calc(d : Data, x : float) -> float { return d.x * x + d.y; }
    func make(q : float) -> Data { return Data(q, q * q); }
}

struct C : ICalculation
{
    typealias Data = float;
    typealias DataSerializer = StandardSerializer<float>;
    func calc(d : Data, x : float) -> float { return d * x; }
    func make(q : float) -> Data { return q; }
}

func factoryAB(id : uint) -> ICalculation
{
    if (id == 0)
        return A();
    else
        return B();
}

func f(id : uint, q : float) -> float
{
    let obj = factoryAB(id);
    var d : obj.Data = obj.make(q);
    obj.DataSerializer.serialize(d, outputBuffer);
    outputBuffer[2] = float(id);
    return 0;
}

func g(x : float) -> float
{
    var id : uint = uint(outputBuffer[2]);
    let obj = factoryAB(id);
    var d : obj.Data = obj.DataSerializer.deserialize(outputBuffer);
    return obj.calc(d, x);
    // REPORT: note[E50102]: generated dynamic dispatch code
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    f(0, 3.0f);
    outputBuffer[3] = g(2.0f);
    f(1, 2.0f);
    outputBuffer[4] = g(2.0f);

    // Clear the first 3 elements
    outputBuffer[0] = 0.0f;
    outputBuffer[1] = 0.0f;
    outputBuffer[2] = 0.0f;

    // CHECK: 0.0
    // CHECK: 0.0
    // CHECK: 0.0
    // CHECK: 12.0
    // CHECK: 8.0
}