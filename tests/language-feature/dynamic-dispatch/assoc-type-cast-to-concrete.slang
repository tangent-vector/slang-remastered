//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -entry computeMain -stage compute

//
// Limitation: Direct Cast to Concrete Type
//
// Cannot cast associated type value to a concrete type directly.
// If Element is constrained to types that can convert to float (or if the concrete
// type is int), then float(x) should work. The compiler should be able to emit a
// dynamic dispatch that performs the appropriate conversion based on the runtime type.
//

interface IContainer
{
    associatedtype Element;
    func get() -> Element;
}

struct IntContainer : IContainer
{
    typealias Element = int;
    var val : int;

    init(v : int) { val = v; }

    func get() -> int { return val; }
}

struct FloatContainer : IContainer
{
    typealias Element = float;
    var val : float;

    init(v : float) { val = v; }

    func get() -> float { return val; }
}

func makeContainer(id : int) -> IContainer
{
    if (id == 0)
        return IntContainer(42);
    else
        return FloatContainer(3.5);
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    let obj = makeContainer(0);
    var x : obj.Element = obj.get();

    // Cannot cast associated type value to float directly
    // CHECK: error[E30019]
    outputBuffer[0] = float(x);
}
