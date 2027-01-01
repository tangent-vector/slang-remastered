// Auto-inference of AnyValue size when implementations have significantly
// different sizes. The compiler computes the maximum size needed across all
// conforming types when no explicit [anyValueSize] attribute is provided.
//
// Unlike simple.slang (empty structs with zero-byte data fields), this test
// uses types with a 4:1 size ratio (4 bytes vs 16 bytes) to exercise the
// "pick the maximum" inference logic.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
//TEST:SIMPLE(filecheck=SIZE):-target spirv-asm -stage compute -entry computeMain -dump-ir-after inferAnyValueSizeWhereNecessary

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// No [anyValueSize] -- the compiler infers from the largest conforming type.
interface IShape
{
    func compute() -> int;
}

// Small implementation: 1 int field = 4 bytes
struct Circle : IShape
{
    var radius : int;
    func compute() -> int { return radius * radius; }
}

// Large implementation: 4 int fields = 16 bytes.
// The inferred AnyValue size must be at least 16 to fit this type.
struct Rectangle : IShape
{
    var x : int;
    var y : int;
    var width : int;
    var height : int;
    func compute() -> int { return width * height; }
}

func createShape(id : uint) -> IShape
{
    var s : IShape;
    if (id == 0)
    {
        var c : Circle;
        c.radius = 5;
        s = c;
    }
    else
    {
        var r : Rectangle;
        r.x = 0;
        r.y = 0;
        r.width = 3;
        r.height = 4;
        s = r;
    }
    return s;
}

[shader("compute")]
[numthreads(2, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var s : IShape = createShape(dispatchThreadID.x);
    outputBuffer[dispatchThreadID.x] = s.compute();
    // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 2 possible types:
}
// Verify inferred AnyValueSize and struct sizes via IR dump.
// SIZE: AnyValueSize(16 : Int)
// SIZE: SizeAndAlignment({{.*}}, 4 : Int64, {{.*}})
// SIZE: struct %Circle
// SIZE: SizeAndAlignment({{.*}}, 16 : Int64, {{.*}})
// SIZE: struct %Rectangle
// Circle(radius=5): 5*5 = 25
// Rectangle(3x4): 3*4 = 12
// CHECK: 25
// CHECK: 12
