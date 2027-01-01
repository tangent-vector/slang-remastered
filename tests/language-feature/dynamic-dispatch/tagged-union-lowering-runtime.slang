// Runtime regression for https://github.com/shader-slang/slang/issues/11917.
//
// Companion to tagged-union-lowering-gated.slang (which is a compile/emission guard). This test
// actually EXECUTES the dynamic dispatch that `lowerTaggedUnionTypes` lowers: an `IShape`-typed
// value whose concrete type (`Square` or `Rect`) is chosen at runtime is a tagged union (a tag
// selecting the witness table, plus a payload), and calling `area()` through it must dispatch to
// the correct implementation. If the pass's gate wrongly skipped the lowering, dispatch would break
// and the computed areas would be wrong — so the checked values below are the runtime guard.
//
// Runs on the CPU target so it executes in CI without a GPU; also covered on the GPU targets.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

[anyValueSize(16)]
interface IShape
{
    func area() -> int;
}

struct Square : IShape
{
    var side : int;
    func area() -> int { return side * side; }
}

struct Rect : IShape
{
    var w : int;
    var h : int;
    func area() -> int { return w * h; }
}

//TEST_INPUT: type_conformance Square:IShape = 0
//TEST_INPUT: type_conformance Rect:IShape = 1

// Passing through an `IShape`-typed local defeats static specialization at the call site, so the
// compiler must build a dynamic (tagged-union) representation that can hold either concrete type.
func areaOf(s : IShape) -> int
{
    return s.area();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] i : uint)
{
    var s : IShape;
    // Even threads take a Square, odd threads take a Rect: both concrete types flow through the
    // same `IShape` local, forcing the tagged-union representation and runtime dispatch.
    if ((i & 1) == 0)
    {
        var sq : Square = Square(3);   // area = 9
        s = sq;
    }
    else
    {
        var r : Rect = Rect(2, 4);   // area = 8
        s = r;
    }
    outputBuffer[i] = areaOf(s);
}

// Thread 0: Square area 9; thread 1: Rect area 8; thread 2: Square 9; thread 3: Rect 8.
// CHECK: 9
// CHECK-NEXT: 8
// CHECK-NEXT: 9
// CHECK-NEXT: 8
