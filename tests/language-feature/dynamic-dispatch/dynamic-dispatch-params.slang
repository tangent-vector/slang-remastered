//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Test for GitHub issue #9838: Dynamic Dispatch with Dynamic Dispatch Parameters
// Interface methods that take other dynamically-typed interface parameters should work correctly.
// This tests nested dynamic dispatch where ICombiner.combine takes IFoo and IBar as existential params.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IFoo
{
    func eval() -> float;
}

interface IBar
{
    func weight() -> float;
}

interface ICombiner
{
    func combine(foo : IFoo, bar : IBar) -> float; // Both params are existential
}

struct FooA : IFoo
{
    var val : float;
    func eval() -> float { return val; }
}

struct FooB : IFoo
{
    var val : float;
    func eval() -> float { return val * 2.0; }
}

struct BarA : IBar
{
    var val : float;
    func weight() -> float { return val; }
}

struct BarB : IBar
{
    var val : float;
    func weight() -> float { return val * 0.5; }
}

struct MulCombiner : ICombiner
{
    var dummy : float;  // Data field for createDynamicObject

    func combine(foo : IFoo, bar : IBar) -> float
    {
        // Nested dynamic dispatch: foo.eval() and bar.weight()
        return foo.eval() * bar.weight();
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-4]]:
    }
}

struct AddCombiner : ICombiner
{
    var dummy : float;  // Data field for createDynamicObject

    func combine(foo : IFoo, bar : IBar) -> float
    {
        // Different combiner implementation
        return foo.eval() + bar.weight();
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-4]]:
    }
}

// Create interface values with runtime type IDs to prevent compile-time specialization
func createFoo(id : uint, data : float) -> IFoo
{
    return createDynamicObject<IFoo>(id, data);
}

func createBar(id : uint, data : float) -> IBar
{
    return createDynamicObject<IBar>(id, data);
}

func createCombiner(id : uint, dummy : float) -> ICombiner
{
    return createDynamicObject<ICombiner>(id, dummy);
}

func testCombine(combinerId : uint, fooId : uint, fooData : float, barId : uint, barData : float) -> float
{
    var c : ICombiner = createCombiner(combinerId, 0.0);
    var f : IFoo = createFoo(fooId, fooData);
    var b : IBar = createBar(barId, barData);

    // Triple dynamic dispatch happens here:
    // 1. Dispatch to correct ICombiner implementation
    // 2. Inside combine(), dispatch foo.eval()
    // 3. Inside combine(), dispatch bar.weight()
    return c.combine(f, b);
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

//TEST_INPUT: type_conformance FooA:IFoo = 0
//TEST_INPUT: type_conformance FooB:IFoo = 1
//TEST_INPUT: type_conformance BarA:IBar = 0
//TEST_INPUT: type_conformance BarB:IBar = 1
//TEST_INPUT: type_conformance MulCombiner:ICombiner = 0
//TEST_INPUT: type_conformance AddCombiner:ICombiner = 1

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Test 1: MulCombiner(0) with FooA(0, 1.0) * BarA(0, 0.5) = 1.0 * 0.5 = 0.5
    outputBuffer[0] = testCombine(0, 0, 1.0, 0, 0.5);
    // CHECK: 0.5

    // Test 2: MulCombiner(0) with FooB(1, 1.0) * BarB(1, 1.0) = 2.0 * 0.5 = 1.0
    outputBuffer[1] = testCombine(0, 1, 1.0, 1, 1.0);
    // CHECK: 1.0

    // Test 3: AddCombiner(1) with FooA(0, 1.0) + BarA(0, 0.5) = 1.0 + 0.5 = 1.5
    outputBuffer[2] = testCombine(1, 0, 1.0, 0, 0.5);
    // CHECK: 1.5

    // Test 4: AddCombiner(1) with FooB(1, 1.0) + BarB(1, 1.0) = 2.0 + 0.5 = 2.5
    outputBuffer[3] = testCombine(1, 1, 1.0, 1, 1.0);
    // CHECK: 2.5
}
