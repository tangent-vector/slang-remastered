// One-argument `createDynamicObject<T>(typeId)` now works for all three
// generic-interface shapes that #10063 documented as failing:
//   1. Concrete specialization: createDynamicObject<ICalculator<float>>
//   2. Open type parameter:     createDynamicObject<ICalculator<T>>
//   3. Interface type argument: createDynamicObject<ICalculator<IFoo>>

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IFoo
{
    func eval() -> float;
}

struct FooA : IFoo
{
    func eval() -> float { return 7.0; }
}

interface ICalculator<T>
{
    func compute(a : T, b : T) -> T;
}

struct Adder : ICalculator<float>
{
    func compute(a : float, b : float) -> float { return a + b; }
}

struct Multiplier : ICalculator<float>
{
    func compute(a : float, b : float) -> float { return a * b; }
}

struct FooCalculator : ICalculator<IFoo>
{
    func compute(a : IFoo, b : IFoo) -> IFoo { return a; }
}

//TEST_INPUT: type_conformance Adder:ICalculator<float> = 0
//TEST_INPUT: type_conformance Multiplier:ICalculator<float> = 1
//TEST_INPUT: type_conformance FooA:IFoo = 2
//TEST_INPUT: type_conformance FooCalculator:ICalculator<IFoo> = 3

// Case 1: Concrete specialization — dispatch through ICalculator<float>.
func createCalcFloat(id : uint) -> ICalculator<float>
{
    return createDynamicObject<ICalculator<float>>(id);
}

// Case 2: Open type parameter — the generic is re-specialized at each caller.
func createCalcGeneric<T>(id : uint) -> ICalculator<T>
{
    return createDynamicObject<ICalculator<T>>(id);
}

// Case 3: Interface type as type argument.
func createCalcInterface(id : uint) -> ICalculator<IFoo>
{
    return createDynamicObject<ICalculator<IFoo>>(id);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let calcFloat = createCalcFloat(0);
    outputBuffer[0] = calcFloat.compute(3.0, 4.0);
    // Adder(3, 4) = 7
    // CHECK: 7.0

    let calcGeneric = createCalcGeneric<float>(1);
    outputBuffer[1] = calcGeneric.compute(3.0, 4.0);
    // Multiplier(3, 4) = 12
    // CHECK-NEXT: 12.0

    let calcInterface = createCalcInterface(3);
    let foo = createDynamicObject<IFoo>(2);
    // FooCalculator returns its first operand; foo.eval() = 7.
    outputBuffer[2] = calcInterface.compute(foo, foo).eval();
    // CHECK-NEXT: 7.0
}
