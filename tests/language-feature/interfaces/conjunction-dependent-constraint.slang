// conjunction-dependent-constraint.slang

// Test a constraint that depends on an earlier conjunction: `T : IFoo<R>` needs the witnesses
// of both constraints flattened from `R : IA & IB`.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IA
{
    func getA() -> int;
}

interface IB
{
    func getB() -> int;
}

struct Value : IA & IB
{
    var v : int;
    func getA() -> int { return v; }
    func getB() -> int { return v * 10; }
}

interface IFoo<R : IA & IB>
{
    func apply(r : R) -> int;
}

struct Foo<R : IA & IB> : IFoo<R>
{
    var offset : int;
    func apply(r : R) -> int { return r.getA() + r.getB() + offset; }
}

// The dependent constraint follows the conjunction in the same generic parameter list.
func applyFoo<R : IA & IB, T : IFoo<R>>(foo : T, r : R) -> int
{
    return foo.apply(r);
}

// The same, with the conjunction written as separate `where` clauses.
func applyFooWhere<R, T>(foo : T, r : R) -> int
    where R : IA
    where R : IB
    where T : IFoo<R>
{
    return foo.apply(r);
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

// CHECK: 11
// CHECK: 12
// CHECK: 22
// CHECK: 23
// CHECK: 33
// CHECK: 34
// CHECK: 44
// CHECK: 45

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var r : Value = Value(tid.x + 1);
    var foo : Foo<Value> = Foo<Value>(0);
    var foo1 : Foo<Value> = Foo<Value>(1);
    outputBuffer[tid.x * 2 + 0] = applyFoo<Value, Foo<Value>>(foo, r);
    outputBuffer[tid.x * 2 + 1] = applyFooWhere<Value, Foo<Value>>(foo1, r);
}
