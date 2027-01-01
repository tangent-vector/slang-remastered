//TEST:SIMPLE(diag=CHECK):-target spirv -entry computeMain -stage compute

//
// Associated types of a mutable variable: `[mutating]` methods
//
// A `[mutating]` method needs a mutable variable, and every access to a mutable variable of
// interface type opens the value that the variable holds at that point. A value that
// `obj.get()` returned therefore does not have the type that `obj.set` expects: `obj` can
// hold a container with another element type by the time `set` runs.
//

interface IContainer
{
    associatedtype Element;
    func get() -> Element;
    [mutating] func set(e : Element);
    func toFloat() -> float;
}

struct IntContainer : IContainer
{
    typealias Element = int;
    var val : int;

    init(v : int) { val = v; }

    func get() -> int { return val; }
    [mutating] func set(e : int) { val = e; }
    func toFloat() -> float { return float(val); }
}

struct FloatContainer : IContainer
{
    typealias Element = float;
    var val : float;

    init(v : float) { val = v; }

    func get() -> float { return val; }
    [mutating] func set(e : float) { val = e; }
    func toFloat() -> float { return val; }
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
    var obj = makeContainer(0);
    let x = obj.get();
    obj.set(x);
//CHECK:    ^ E30019
//CHECK:    ^ expected an expression of type

    obj.set(obj.get());
//CHECK:           ^ E30019
//CHECK:           ^ expected an expression of type

    outputBuffer[0] = obj.toFloat();
}
