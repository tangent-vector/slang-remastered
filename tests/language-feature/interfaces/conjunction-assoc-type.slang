// conjunction-assoc-type.slang

// Test that `&` works in associated type constraints.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IReadable
{
    func read() -> int;
}

interface IWritable
{
    [mutating] func write(v : int);
}

// Interface with an associated type constrained by a conjunction.
interface IContainer
{
    associatedtype Element : IReadable & IWritable;

    func getElement() -> Element;
}

struct MyElement : IReadable & IWritable
{
    var val : int;

    func read() -> int { return val; }

    [mutating] func write(v : int) { val = v; }
}

struct MyContainer : IContainer
{
    typealias Element = MyElement;
    var stored : int;

    func getElement() -> MyElement
    {
        var e : MyElement;
        e.val = stored;
        return e;
    }
}

func transformElement<C : IContainer>(container : C) -> int
{
    // The associated type Element should satisfy both IReadable and IWritable.
    var elem : C.Element = container.getElement();
    var original : int = elem.read();
    elem.write(original * 3);
    return elem.read();
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

// CHECK: 0
// CHECK: 3
// CHECK: 6
// CHECK: 9

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var c : MyContainer;
    c.stored = tid.x;
    outputBuffer[tid.x] = transformElement(c);
}
