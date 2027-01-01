// conjunction-inheritance-decl.slang

// Test that `&` in an inheritance declaration is flattened
// into individual conformances (e.g. `struct Foo : IBar & IBaz`).

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IFoo
{
    func getFoo() -> int;
}

interface IBar
{
    func getBar() -> int;
}

// Use `&` directly in the inheritance clause instead of separate conformances.
struct MyStruct : IFoo & IBar
{
    var x : int;
    var y : int;

    func getFoo() -> int { return x; }
    func getBar() -> int { return y; }
}

func combine<T : IFoo & IBar>(val : T) -> int
{
    return val.getFoo() * 10 + val.getBar();
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

// CHECK: 12
// CHECK: 34
// CHECK: 56
// CHECK: 78

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var s : MyStruct;
    s.x = tid.x * 2 + 1;
    s.y = tid.x * 2 + 2;
    outputBuffer[tid.x] = combine(s);
}
