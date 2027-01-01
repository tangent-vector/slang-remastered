// Test: Generic methods with interface type constraints (method<T : IFoo>()) called through
// dynamic dispatch. Verifies that when T is constrained to a user-defined interface,
// specializations dispatch correctly at runtime.
// See also: generic-method-dispatch.slang (unconstrained generics), issue #9886

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

// User-defined interface used as a type constraint
interface IValue
{
    func get() -> float;
}

struct Constant : IValue
{
    var val : float;
    func get() -> float { return val; }
}

struct Doubled : IValue
{
    var val : float;
    func get() -> float { return val * 2.0; }
}

// Interface whose methods have generic type parameters constrained by IValue
interface IProcessor
{
    // Generic method: T must conform to IValue
    func compute<T : IValue>(v : T) -> float;
    func computeScaled<T : IValue>(v : T, scale : float) -> float;
}

struct AddOneProcessor : IProcessor
{
    func compute<T : IValue>(v : T) -> float { return v.get() + 1.0; }
    func computeScaled<T : IValue>(v : T, scale : float) -> float { return v.get() * scale + 1.0; }
}

struct NegateProcessor : IProcessor
{
    func compute<T : IValue>(v : T) -> float { return -(v.get()); }
    func computeScaled<T : IValue>(v : T, scale : float) -> float { return -(v.get() * scale); }
}

func makeProcessor(id : int) -> IProcessor
{
    if (id == 0) return AddOneProcessor();
    else return NegateProcessor();
}

// Test: compute<Constant> dispatched through IProcessor
func testComputeConstant(id : int, val : float) -> float
{
    var p : IProcessor = makeProcessor(id);
    var c : Constant = Constant(val);
    return p.compute<Constant>(c);
    // REPORT-DAG: note[E5010{{[23]}}]: generated {{.*}} dynamic dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

// Test: compute<Doubled> — same method, different conforming type argument
func testComputeDoubled(id : int, val : float) -> float
{
    var p : IProcessor = makeProcessor(id);
    var d : Doubled = Doubled(val);
    return p.compute<Doubled>(d);
    // REPORT-DAG: note[E5010{{[23]}}]: generated {{.*}} dynamic dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

// Test: two-argument generic method with interface constraint
func testComputeScaled(id : int, val : float, scale : float) -> float
{
    var p : IProcessor = makeProcessor(id);
    var c : Constant = Constant(val);
    return p.computeScaled<Constant>(c, scale);
    // REPORT-DAG: note[E5010{{[23]}}]: generated {{.*}} dynamic dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // id is a runtime value (== 0 for the single thread) so the compiler cannot
    // propagate constants into the helper functions and optimize away the dispatch.

    // compute<Constant>: AddOneProcessor returns val+1, NegateProcessor returns -val
    outputBuffer[0] = testComputeConstant(id,     4.0);  // CHECK: 5
    outputBuffer[1] = testComputeConstant(id + 1, 4.0);  // CHECK: -4

    // compute<Doubled>: same method, different T — Doubled.get() = val*2
    // AddOneProcessor: 3.0*2 + 1 = 7, NegateProcessor: -(3.0*2) = -6
    outputBuffer[2] = testComputeDoubled(id,     3.0);   // CHECK: 7
    outputBuffer[3] = testComputeDoubled(id + 1, 3.0);   // CHECK: -6

    // computeScaled<Constant>: AddOneProcessor returns val*scale+1, NegateProcessor returns -(val*scale)
    outputBuffer[4] = testComputeScaled(id,     2.0, 3.0); // CHECK: 7
    outputBuffer[5] = testComputeScaled(id + 1, 2.0, 3.0); // CHECK: -6
}
