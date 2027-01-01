// Auto-inference of AnyValue size with many implementations of varying sizes.
// The compiler must select the maximum size across ALL conforming types, even
// those not used at a particular dispatch site.
//
// Four implementations with sizes: 4, 8, 16, and 32 bytes. The inferred
// AnyValue size must be at least 32 to accommodate the largest.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
//TEST:SIMPLE(filecheck=SIZE):-target spirv-asm -stage compute -entry computeMain -dump-ir-after inferAnyValueSizeWhereNecessary

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// No [anyValueSize] -- compiler infers from the largest conforming type.
interface IData
{
    func sum() -> int;
}

// 4 bytes: 1 int
struct Tiny : IData
{
    var a : int;
    func sum() -> int { return a; }
}

// 8 bytes: 2 ints
struct Small : IData
{
    var a : int;
    var b : int;
    func sum() -> int { return a + b; }
}

// 16 bytes: 4 ints
struct Medium : IData
{
    var a : int;
    var b : int;
    var c : int;
    var d : int;
    func sum() -> int { return a + b + c + d; }
}

// 32 bytes: 8 ints -- this is the largest, drives the inferred size
struct Large : IData
{
    var a : int;
    var b : int;
    var c : int;
    var d : int;
    var e : int;
    var f : int;
    var g : int;
    var h : int;
    func sum() -> int { return a + b + c + d + e + f + g + h; }
}

func createIData(id : uint) -> IData
{
    var d : IData;
    if (id == 0)
    {
        var t : Tiny;
        t.a = 1;
        d = t;
    }
    else if (id == 1)
    {
        var s : Small;
        s.a = 2;
        s.b = 3;
        d = s;
    }
    else if (id == 2)
    {
        var m : Medium;
        m.a = 1;
        m.b = 2;
        m.c = 3;
        m.d = 4;
        d = m;
    }
    else
    {
        var l : Large;
        l.a = 1;
        l.b = 2;
        l.c = 3;
        l.d = 4;
        l.e = 5;
        l.f = 6;
        l.g = 7;
        l.h = 8;
        d = l;
    }
    return d;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var d : IData = createIData(dispatchThreadID.x);
    outputBuffer[dispatchThreadID.x] = d.sum();
    // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 4 possible types:
}
// Verify inferred AnyValueSize and struct sizes via IR dump.
// SIZE: AnyValueSize(32 : Int)
// SIZE: SizeAndAlignment({{.*}}, 4 : Int64, {{.*}})
// SIZE: struct %Tiny
// SIZE: SizeAndAlignment({{.*}}, 8 : Int64, {{.*}})
// SIZE: struct %Small
// SIZE: SizeAndAlignment({{.*}}, 16 : Int64, {{.*}})
// SIZE: struct %Medium
// SIZE: SizeAndAlignment({{.*}}, 32 : Int64, {{.*}})
// SIZE: struct %Large
// Tiny: 1
// Small: 2+3 = 5
// Medium: 1+2+3+4 = 10
// Large: 1+2+3+4+5+6+7+8 = 36
// CHECK: 1
// CHECK: 5
// CHECK: 10
// CHECK: 36
