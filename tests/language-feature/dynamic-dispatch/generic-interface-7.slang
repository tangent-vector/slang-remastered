// Generic interfaces with multiple type parameters should support
// dynamic dispatch. Tests IConverter<T, U> where T and U are different
// types, verifying that multi-parameter generic interfaces dispatch correctly.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IConverter<T, U>
{
    func convert(input : T) -> U;
}

struct IntToFloatScale : IConverter<int, float>
{
    func convert(input : int) -> float { return float(input) * 2.5; }
}

struct IntToFloatNegate : IConverter<int, float>
{
    func convert(input : int) -> float { return float(-input); }
}

func makeConverter(id : int) -> IConverter<int, float>
{
    if (id == 0) return IntToFloatScale();
    else return IntToFloatNegate();
}

func test(id : int, input : int) -> float
{
    let conv = makeConverter(id);
    return conv.convert(input);
//REPORT: generated dynamic dispatch code for this site. 2 possible types
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // IntToFloatScale: 4 * 2.5 = 10.0
    outputBuffer[0] = test(0, 4); // CHECK: 10.0
    // IntToFloatNegate: -4 = -4.0
    outputBuffer[1] = test(1, 4); // CHECK: -4.0
}
