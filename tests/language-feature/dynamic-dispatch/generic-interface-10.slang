// Nested generic interfaces: a generic interface whose method returns
// another generic interface type. Tests that dynamic dispatch works
// when generic interfaces are composed.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IValue<T>
{
    func get() -> T;
}

struct FloatConst : IValue<float>
{
    var val : float;
    func get() -> float { return val; }
}

struct FloatDouble : IValue<float>
{
    var val : float;
    func get() -> float { return val * 2.0; }
}

func makeValue(id : int, v : float) -> IValue<float>
{
    if (id == 0) return FloatConst(v);
    else return FloatDouble(v);
}

interface IProcessor<T>
{
    func process(input : IValue<T>) -> T;
}

struct AddOneProcessor : IProcessor<float>
{
    func process(input : IValue<float>) -> float
    {
        return input.get() + 1.0;
//REPORT: generated dynamic dispatch code for this site. 2 possible types
    }
}

struct SquareProcessor : IProcessor<float>
{
    func process(input : IValue<float>) -> float
    {
        let x = input.get();
        return x * x;
    }
}

func makeProcessor(id : int) -> IProcessor<float>
{
    if (id == 0) return AddOneProcessor();
    else return SquareProcessor();
}

func test(procId : int, valId : int, v : float) -> float
{
    let proc = makeProcessor(procId);
    let val = makeValue(valId, v);
    return proc.process(val);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // AddOneProcessor + FloatConst(5.0): 5.0 + 1.0 = 6.0
    outputBuffer[0] = test(0, 0, 5.0); // CHECK: 6.0
    // AddOneProcessor + FloatDouble(5.0): 10.0 + 1.0 = 11.0
    outputBuffer[1] = test(0, 1, 5.0); // CHECK: 11.0
    // SquareProcessor + FloatConst(3.0): 3.0 * 3.0 = 9.0
    outputBuffer[2] = test(1, 0, 3.0); // CHECK: 9.0
    // SquareProcessor + FloatDouble(3.0): 6.0 * 6.0 = 36.0
    outputBuffer[3] = test(1, 1, 3.0); // CHECK: 36.0
}
