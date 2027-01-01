// Generic interfaces with concrete type specialization should support
// dynamic dispatch. This tests ICalculator<T> specialized as
// ICalculator<float> with a factory function returning the interface type.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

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

func makeCalc(id : int) -> ICalculator<float>
{
    if (id == 0) return Adder();
    else return Multiplier();
}

func test(id : int, a : float, b : float) -> float
{
    let calc = makeCalc(id);
    return calc.compute(a, b);
//REPORT: generated dynamic dispatch code for this site. 2 possible types
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = test(0, 3.0, 4.0); // CHECK: 7.0
    outputBuffer[1] = test(1, 3.0, 4.0); // CHECK: 12.0
}
