// Returning a Tuple<IFoo, int> from a dynamically dispatched interface method.
// Previously crashed the compiler during tuple lowering (assert failure:
// loweredTupleInfo in slang-ir-lower-tuple-types.cpp). Fixed by improvements
// to dispatch wrapper code generation. (#10172)

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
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
    func createWithMeta() -> Tuple<IFoo, int>;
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

    func createWithMeta() -> Tuple<IFoo, int>
    {
        var result : Tuple<IFoo, int> = Tuple<IFoo, int>(FooB(5.0), 42);
        return result;
    }
}

struct FactoryB : IFactory
{
    var dummy : float;

    func createWithMeta() -> Tuple<IFoo, int>
    {
        var result : Tuple<IFoo, int> = Tuple<IFoo, int>(FooA(6.0), 99);
        return result;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // FactoryA.createWithMeta() -> (FooB(5.0), 42)
    // FooB(5.0).eval() = 5.0 * 2.0 = 10.0, plus 42 = 52.0
    var factoryA : IFactory = createDynamicObject<IFactory>(uint(0), 0.0);
    var pairA : Tuple<IFoo, int> = factoryA.createWithMeta();
    outputBuffer[0] = pairA._0.eval() + float(pairA._1);
    // CHECK: 52.0

    // FactoryB.createWithMeta() -> (FooA(6.0), 99)
    // FooA(6.0).eval() = 6.0, plus 99 = 105.0
    var factoryB : IFactory = createDynamicObject<IFactory>(uint(1), 0.0);
    var pairB : Tuple<IFoo, int> = factoryB.createWithMeta();
    outputBuffer[1] = pairB._0.eval() + float(pairB._1);
    // CHECK: 105.0

    // Test extracting just the interface element
    outputBuffer[2] = pairA._0.eval();
    // CHECK: 10.0

    // Test extracting just the int element
    outputBuffer[3] = float(pairB._1);
    // CHECK: 99.0
}
