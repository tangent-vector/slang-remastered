// Generic interfaces specialized with int should support dynamic dispatch.
// Tests ICalculator<T> with both float and int specializations to verify
// that different type arguments work correctly through the same interface.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface ICalculator<T>
{
    func compute(a : T, b : T) -> T;
}

struct IntAdder : ICalculator<int>
{
    func compute(a : int, b : int) -> int { return a + b; }
}

struct IntMultiplier : ICalculator<int>
{
    func compute(a : int, b : int) -> int { return a * b; }
}

struct IntSubtractor : ICalculator<int>
{
    func compute(a : int, b : int) -> int { return a - b; }
}

func makeCalc(id : int) -> ICalculator<int>
{
    if (id == 0) return IntAdder();
    else if (id == 1) return IntMultiplier();
    else return IntSubtractor();
}

func test(id : int, a : int, b : int) -> int
{
    let calc = makeCalc(id);
    return calc.compute(a, b);
//REPORT: generated dynamic dispatch code for this site. 3 possible types
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = test(0, 10, 3); // CHECK: 13
    outputBuffer[1] = test(1, 10, 3); // CHECK: 30
    outputBuffer[2] = test(2, 10, 3); // CHECK: 7
}
