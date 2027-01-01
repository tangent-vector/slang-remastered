//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -entry computeMain -stage compute

//
// Limitation: Cross-Object Data Passing
//
// Cannot pass associated type data between two interface variants, even when
// they're the same concrete type. When obj1 and obj2 are created from the same
// factory and have the same concrete type, their associated types are identical
// at runtime. The compiler treats obj1.Data and obj2.Data as different types,
// but they resolve to the same concrete type and should be interchangeable.
//

interface IProcessor
{
    associatedtype Data;
    func make() -> Data;
    func process(d : Data) -> float;
}

struct FloatProcessor : IProcessor
{
    typealias Data = float;
    var val : float;

    init(v : float) { val = v; }

    func make() -> float { return val; }
    func process(d : float) -> float { return d * 2.0; }
}

struct IntProcessor : IProcessor
{
    typealias Data = int;
    var val : int;

    init(v : int) { val = v; }

    func make() -> int { return val; }
    func process(d : int) -> float { return float(d) + 0.5; }
}

func makeProcessor(id : int) -> IProcessor
{
    if (id == 0)
        return FloatProcessor(3.5);
    else
        return IntProcessor(42);
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    let obj1 = makeProcessor(0);
    let obj2 = makeProcessor(0);  // Same concrete type as obj1

    var d : obj1.Data = obj1.make();

    // Cannot pass obj1.Data to obj2.process(), even though both are the same type
    // CHECK: error[E30019]
    outputBuffer[0] = obj2.process(d);
}
