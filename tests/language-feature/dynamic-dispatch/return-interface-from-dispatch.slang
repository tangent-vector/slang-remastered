// Dynamically dispatched methods returning interface-typed values.
// Wrapper functions must correctly handle packing for:
// 1. Direct interface return values (tag + AnyValue)
// 2. Out parameters writing back complete existential representations
// 3. Inout parameters preserving the ability to change concrete type
//
// For composite return containing interfaces (Tuple<IFoo, int>), see
// return-interface-tuple-limitation.slang (fixed in #10172).

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT: type_conformance FactoryA:IFactory = 0
//TEST_INPUT: type_conformance FactoryB:IFactory = 1
//TEST_INPUT: type_conformance FooA:IFoo = 0
//TEST_INPUT: type_conformance FooB:IFoo = 1

interface IFoo
{
    func eval() -> float;
}

interface IFactory
{
    func create() -> IFoo;
    func createOut(result : out IFoo);
    func modify(item : inout IFoo);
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

struct FactoryA : IFactory
{
    var dummy : float;
    func create() -> IFoo { return FooA(3.0); }
    func createOut(result : out IFoo) { result = FooA(7.0); }
    func modify(item : inout IFoo) { item = FooB(11.0); }
}

struct FactoryB : IFactory
{
    var dummy : float;
    func create() -> IFoo { return FooB(4.0); }
    func createOut(result : out IFoo) { result = FooB(8.0); }
    func modify(item : inout IFoo) { item = FooA(13.0); }
}

func createFactory(id : uint) -> IFactory
{
    return createDynamicObject<IFactory>(id, 0.0);
}

func testCreate(id : int) -> float
{
    var factory : IFactory = createFactory(uint(id));
    var foo : IFoo = factory.create();
    return foo.eval();
//REPORT: generated dynamic dispatch code for this site. 2 possible types
}

func testCreateOut(id : int) -> float
{
    var factory : IFactory = createFactory(uint(id));
    var result : IFoo;
    factory.createOut(result);
    return result.eval();
}

func testModify(id : int) -> float
{
    var factory : IFactory = createFactory(uint(id));
    var item : IFoo = FooA(100.0);
    factory.modify(item);
    return item.eval();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // Pattern 1: Direct interface return
    // FactoryA.create() -> FooA(3.0).eval() = 3.0
    outputBuffer[0] = testCreate(id);
    // CHECK: 3.0
    // FactoryB.create() -> FooB(4.0).eval() = 4.0 * 2.0 = 8.0
    outputBuffer[1] = testCreate(id + 1);
    // CHECK: 8.0

    // Pattern 2: Out parameter
    // FactoryA.createOut -> FooA(7.0).eval() = 7.0
    outputBuffer[2] = testCreateOut(id);
    // CHECK: 7.0
    // FactoryB.createOut -> FooB(8.0).eval() = 8.0 * 2.0 = 16.0
    outputBuffer[3] = testCreateOut(id + 1);
    // CHECK: 16.0

    // Pattern 3: Inout parameter (concrete type changes)
    // FactoryA.modify(FooA(100)) -> replaces with FooB(11.0) -> 11.0 * 2.0 = 22.0
    outputBuffer[4] = testModify(id);
    // CHECK: 22.0
    // FactoryB.modify(FooA(100)) -> replaces with FooA(13.0) -> 13.0
    outputBuffer[5] = testModify(id + 1);
    // CHECK: 13.0
}
