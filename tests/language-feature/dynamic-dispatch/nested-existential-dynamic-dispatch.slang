// Test for GitHub issue #9839: Existential Values Nested in Composite Types
//
// Core scenario: dynamically dispatched interface methods receive structs/arrays
// containing nested existentials. The existential must survive the dispatch
// boundary and dispatch correctly inside the implementation.
//
// Patterns tested:
//   1. Single Container (IFoo field) through IProcessor dispatch
//   2. ArrayContainer (IFoo[4]) through IArrayProcessor dispatch
//   3. Two Containers through IDualProcessor dispatch (multiple nested existentials)
//   4. MixedContainer (IFoo + IBar) through IMixedProcessor dispatch
//   5. Container + additional IBar param through IWeightedProcessor (triple dispatch)
//   6. Chained processors: output of one IProcessor feeds another IProcessor

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

// ============================================================
// Interfaces and implementations
// ============================================================

interface IFoo { func eval() -> float; }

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

interface IBar { func weight() -> float; }

struct BarX : IBar
{
    var w : float;
    func weight() -> float { return w; }
}

struct BarY : IBar
{
    var w : float;
    func weight() -> float { return w * 0.5; }
}

// ============================================================
// Composite types containing existentials
// ============================================================

struct Container
{
    var item : IFoo;
    var metadata : int;
}

struct ArrayContainer
{
    var items : IFoo[4];
}

struct MixedContainer
{
    var foo : IFoo;
    var bar : IBar;
}

// ============================================================
// Pattern 1: Single Container through IProcessor dispatch
// ============================================================

interface IProcessor { func process(c : Container) -> float; }

struct ScaleProcessor : IProcessor
{
    var factor : float;
    func process(c : Container) -> float
    {
        return c.item.eval() * factor + float(c.metadata);
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
    }
}

struct OffsetProcessor : IProcessor
{
    var offset : float;
    func process(c : Container) -> float
    {
        return c.item.eval() + offset + float(c.metadata);
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
    }
}

// ============================================================
// Pattern 2: ArrayContainer through IArrayProcessor dispatch
// ============================================================

interface IArrayProcessor { func processArray(ac : ArrayContainer) -> float; }

struct ArraySumProcessor : IArrayProcessor
{
    var dummy : float;
    func processArray(ac : ArrayContainer) -> float
    {
        var sum : float = 0.0;
        for (var i : int = 0; i < 4; i++)
            sum += ac.items[i].eval();
        return sum;
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-3]]:
    }
}

struct ArrayMaxProcessor : IArrayProcessor
{
    var dummy : float;
    func processArray(ac : ArrayContainer) -> float
    {
        var m : float = ac.items[0].eval();
        for (var i : int = 1; i < 4; i++)
        {
            var v : float = ac.items[i].eval();
            if (v > m) m = v;
        }
        return m;
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-5]]:
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-10]]:
    }
}

// ============================================================
// Pattern 3: Two Containers through IDualProcessor dispatch
// ============================================================

interface IDualProcessor { func processDual(a : Container, b : Container) -> float; }

struct DualScaleProcessor : IDualProcessor
{
    var dummy : float;
    func processDual(a : Container, b : Container) -> float
    {
        return a.item.eval() * b.item.eval();
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-4]]:
    }
}

struct DualAddProcessor : IDualProcessor
{
    var dummy : float;
    func processDual(a : Container, b : Container) -> float
    {
        return a.item.eval() + b.item.eval();
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-4]]:
    }
}

// ============================================================
// Pattern 4: MixedContainer (IFoo + IBar) through IMixedProcessor dispatch
// ============================================================

interface IMixedProcessor { func processMixed(mc : MixedContainer) -> float; }

struct MixedScaleProcessor : IMixedProcessor
{
    var dummy : float;
    func processMixed(mc : MixedContainer) -> float
    {
        return mc.foo.eval() * mc.bar.weight();
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-4]]:
    }
}

struct MixedSumProcessor : IMixedProcessor
{
    var dummy : float;
    func processMixed(mc : MixedContainer) -> float
    {
        return mc.foo.eval() + mc.bar.weight();
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-4]]:
    }
}

// ============================================================
// Pattern 5 & 6: Container + additional IBar param through IWeightedProcessor
// (triple dispatch: on processor, on container's IFoo, on the IBar param)
// ============================================================

interface IWeightedProcessor { func processWeighted(c : Container, w : IBar) -> float; }

struct WeightedProcessor : IWeightedProcessor
{
    var dummy : float;
    func processWeighted(c : Container, w : IBar) -> float
    {
        return c.item.eval() * w.weight();
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-4]]:
    }
}

struct BiasedProcessor : IWeightedProcessor
{
    var dummy : float;
    func processWeighted(c : Container, w : IBar) -> float
    {
        return c.item.eval() + w.weight() + 1.0;
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT-DAG: {{.*}}:[[# @LINE-4]]:
    }
}

// ============================================================
// Type conformances and factory functions
// ============================================================

//TEST_INPUT: type_conformance FooA:IFoo = 0
//TEST_INPUT: type_conformance FooB:IFoo = 1
//TEST_INPUT: type_conformance BarX:IBar = 0
//TEST_INPUT: type_conformance BarY:IBar = 1
//TEST_INPUT: type_conformance ScaleProcessor:IProcessor = 0
//TEST_INPUT: type_conformance OffsetProcessor:IProcessor = 1
//TEST_INPUT: type_conformance ArraySumProcessor:IArrayProcessor = 0
//TEST_INPUT: type_conformance ArrayMaxProcessor:IArrayProcessor = 1
//TEST_INPUT: type_conformance DualScaleProcessor:IDualProcessor = 0
//TEST_INPUT: type_conformance DualAddProcessor:IDualProcessor = 1
//TEST_INPUT: type_conformance MixedScaleProcessor:IMixedProcessor = 0
//TEST_INPUT: type_conformance MixedSumProcessor:IMixedProcessor = 1
//TEST_INPUT: type_conformance WeightedProcessor:IWeightedProcessor = 0
//TEST_INPUT: type_conformance BiasedProcessor:IWeightedProcessor = 1

func createFoo(id : uint, data : float) -> IFoo { return createDynamicObject<IFoo>(id, data); }
func createBar(id : uint, data : float) -> IBar { return createDynamicObject<IBar>(id, data); }
func createProcessor(id : uint, data : float) -> IProcessor { return createDynamicObject<IProcessor>(id, data); }
func createArrayProcessor(id : uint, data : float) -> IArrayProcessor { return createDynamicObject<IArrayProcessor>(id, data); }
func createDualProcessor(id : uint, data : float) -> IDualProcessor { return createDynamicObject<IDualProcessor>(id, data); }
func createMixedProcessor(id : uint, data : float) -> IMixedProcessor { return createDynamicObject<IMixedProcessor>(id, data); }
func createWeightedProcessor(id : uint, data : float) -> IWeightedProcessor { return createDynamicObject<IWeightedProcessor>(id, data); }

// Dispatch helpers

func runProcessor(proc : IProcessor, c : Container) -> float
{
    return proc.process(c);
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

func runArrayProcessor(proc : IArrayProcessor, ac : ArrayContainer) -> float
{
    return proc.processArray(ac);
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

func runDualProcessor(proc : IDualProcessor, a : Container, b : Container) -> float
{
    return proc.processDual(a, b);
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

func runMixedProcessor(proc : IMixedProcessor, mc : MixedContainer) -> float
{
    return proc.processMixed(mc);
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

func runWeightedProcessor(proc : IWeightedProcessor, c : Container, w : IBar) -> float
{
    return proc.processWeighted(c, w);
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

// ============================================================
// Entry point
// ============================================================

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // ----------------------------------------------------------
    // Test 1: Single Container through IProcessor dispatch
    // ScaleProcessor(factor=3.0) + FooA(5.0), metadata=7
    // 5.0 * 3.0 + 7.0 = 22.0
    // ----------------------------------------------------------
    {
        var c : Container;
        c.item = createFoo(uint(id), 5.0);
        c.metadata = 7;
        var proc : IProcessor = createProcessor(uint(id), 3.0);
        outputBuffer[0] = runProcessor(proc, c);
        // CHECK: 22.0
    }

    // ----------------------------------------------------------
    // Test 2: Single Container, different types
    // OffsetProcessor(offset=10.0) + FooB(4.0), metadata=3
    // 4.0*2.0 + 10.0 + 3.0 = 21.0
    // ----------------------------------------------------------
    {
        var c : Container;
        c.item = createFoo(uint(id + 1), 4.0);
        c.metadata = 3;
        var proc : IProcessor = createProcessor(uint(id + 1), 10.0);
        outputBuffer[1] = runProcessor(proc, c);
        // CHECK: 21.0
    }

    // ----------------------------------------------------------
    // Test 3: ArrayContainer through IArrayProcessor (sum)
    // ArraySumProcessor + [FooA(1), FooB(2), FooA(3), FooB(4)]
    // = 1.0 + 4.0 + 3.0 + 8.0 = 16.0
    // ----------------------------------------------------------
    {
        var ac : ArrayContainer;
        ac.items[0] = createFoo(uint(id), 1.0);
        ac.items[1] = createFoo(uint(id + 1), 2.0);
        ac.items[2] = createFoo(uint(id), 3.0);
        ac.items[3] = createFoo(uint(id + 1), 4.0);
        var proc : IArrayProcessor = createArrayProcessor(uint(id), 0.0);
        outputBuffer[2] = runArrayProcessor(proc, ac);
        // CHECK: 16.0
    }

    // ----------------------------------------------------------
    // Test 4: ArrayContainer through IArrayProcessor (max)
    // ArrayMaxProcessor + [FooA(1), FooB(2), FooA(3), FooB(4)]
    // values: 1.0, 4.0, 3.0, 8.0 → max = 8.0
    // ----------------------------------------------------------
    {
        var ac : ArrayContainer;
        ac.items[0] = createFoo(uint(id), 1.0);
        ac.items[1] = createFoo(uint(id + 1), 2.0);
        ac.items[2] = createFoo(uint(id), 3.0);
        ac.items[3] = createFoo(uint(id + 1), 4.0);
        var proc : IArrayProcessor = createArrayProcessor(uint(id + 1), 0.0);
        outputBuffer[3] = runArrayProcessor(proc, ac);
        // CHECK: 8.0
    }

    // ----------------------------------------------------------
    // Test 5: Two Containers through IDualProcessor (multiply)
    // DualScaleProcessor + FooA(3.0) * FooB(2.0) = 3.0 * 4.0 = 12.0
    // ----------------------------------------------------------
    {
        var a : Container;
        a.item = createFoo(uint(id), 3.0);
        a.metadata = 0;
        var b : Container;
        b.item = createFoo(uint(id + 1), 2.0);
        b.metadata = 0;
        var proc : IDualProcessor = createDualProcessor(uint(id), 0.0);
        outputBuffer[4] = runDualProcessor(proc, a, b);
        // CHECK: 12.0
    }

    // ----------------------------------------------------------
    // Test 6: Two Containers through IDualProcessor (add)
    // DualAddProcessor + FooB(5.0) + FooA(7.0) = 10.0 + 7.0 = 17.0
    // ----------------------------------------------------------
    {
        var a : Container;
        a.item = createFoo(uint(id + 1), 5.0);
        a.metadata = 0;
        var b : Container;
        b.item = createFoo(uint(id), 7.0);
        b.metadata = 0;
        var proc : IDualProcessor = createDualProcessor(uint(id + 1), 0.0);
        outputBuffer[5] = runDualProcessor(proc, a, b);
        // CHECK: 17.0
    }

    // ----------------------------------------------------------
    // Test 7: MixedContainer (IFoo + IBar) through IMixedProcessor (scale)
    // MixedScaleProcessor + FooA(6.0) * BarX(3.0) = 6.0 * 3.0 = 18.0
    // ----------------------------------------------------------
    {
        var mc : MixedContainer;
        mc.foo = createFoo(uint(id), 6.0);
        mc.bar = createBar(uint(id), 3.0);
        var proc : IMixedProcessor = createMixedProcessor(uint(id), 0.0);
        outputBuffer[6] = runMixedProcessor(proc, mc);
        // CHECK: 18.0
    }

    // ----------------------------------------------------------
    // Test 8: MixedContainer through IMixedProcessor (sum)
    // MixedSumProcessor + FooB(3.0) + BarY(10.0) = 6.0 + 5.0 = 11.0
    // ----------------------------------------------------------
    {
        var mc : MixedContainer;
        mc.foo = createFoo(uint(id + 1), 3.0);
        mc.bar = createBar(uint(id + 1), 10.0);
        var proc : IMixedProcessor = createMixedProcessor(uint(id + 1), 0.0);
        outputBuffer[7] = runMixedProcessor(proc, mc);
        // CHECK: 11.0
    }

    // ----------------------------------------------------------
    // Test 9: Triple dispatch — Container + IBar param through IWeightedProcessor
    // WeightedProcessor + FooB(4.0) * BarX(2.0) = 8.0 * 2.0 = 16.0
    // Dispatches: (1) IWeightedProcessor, (2) Container's IFoo, (3) IBar param
    // ----------------------------------------------------------
    {
        var c : Container;
        c.item = createFoo(uint(id + 1), 4.0);
        c.metadata = 0;
        var w : IBar = createBar(uint(id), 2.0);
        var proc : IWeightedProcessor = createWeightedProcessor(uint(id), 0.0);
        outputBuffer[8] = runWeightedProcessor(proc, c, w);
        // CHECK: 16.0
    }

    // ----------------------------------------------------------
    // Test 10: Triple dispatch, different combo
    // BiasedProcessor + FooA(3.0) + BarY(8.0) + 1.0 = 3.0 + 4.0 + 1.0 = 8.0
    // ----------------------------------------------------------
    {
        var c : Container;
        c.item = createFoo(uint(id), 3.0);
        c.metadata = 0;
        var w : IBar = createBar(uint(id + 1), 8.0);
        var proc : IWeightedProcessor = createWeightedProcessor(uint(id + 1), 0.0);
        outputBuffer[9] = runWeightedProcessor(proc, c, w);
        // CHECK: 8.0
    }

    // ----------------------------------------------------------
    // Test 11: Chained processors — output of one feeds context for another
    // ScaleProcessor(2.0) on FooA(5.0) metadata=0 → 5.0*2.0+0 = 10.0
    // then OffsetProcessor(10.0) on FooA(10.0) metadata=0 → 10.0+10.0+0 = 20.0
    // ----------------------------------------------------------
    {
        var c1 : Container;
        c1.item = createFoo(uint(id), 5.0);
        c1.metadata = 0;
        var proc1 : IProcessor = createProcessor(uint(id), 2.0);
        var intermediate : float = runProcessor(proc1, c1);

        var c2 : Container;
        c2.item = createFoo(uint(id), intermediate);
        c2.metadata = 0;
        var proc2 : IProcessor = createProcessor(uint(id + 1), 10.0);
        outputBuffer[10] = runProcessor(proc2, c2);
        // CHECK: 20.0
    }

    // ----------------------------------------------------------
    // Test 12: Cross pattern — MixedContainer with swapped type combos
    // MixedScaleProcessor + FooB(2.0) * BarY(6.0) = 4.0 * 3.0 = 12.0
    // ----------------------------------------------------------
    {
        var mc : MixedContainer;
        mc.foo = createFoo(uint(id + 1), 2.0);
        mc.bar = createBar(uint(id + 1), 6.0);
        var proc : IMixedProcessor = createMixedProcessor(uint(id), 0.0);
        outputBuffer[11] = runMixedProcessor(proc, mc);
        // CHECK: 12.0
    }
}
