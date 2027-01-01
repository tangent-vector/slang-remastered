// Nested Tuple<Tuple<T1, T2>, T3> as a field in interface implementations.
// Tests that AnyValue packing handles nested struct-lowered tuples correctly.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface ICompute
{
    func first() -> float;
    func second() -> float;
    func third() -> float;
}

struct NestedPair : ICompute
{
    var data : Tuple<Tuple<int, float>, float>;

    init(a : int, b : float, c : float)
    {
        data = makeTuple(makeTuple(a, b), c);
    }

    func first() -> float { return float(data._0._0); }
    func second() -> float { return data._0._1; }
    func third() -> float { return data._1; }
}

struct FlatTriple : ICompute
{
    var data : Tuple<float, float, float>;

    init(a : float, b : float, c : float)
    {
        data = makeTuple(a, b, c);
    }

    func first() -> float { return data._0; }
    func second() -> float { return data._1; }
    func third() -> float { return data._2; }
}

func makeCompute(id : int) -> ICompute
{
    if (id == 0)
        return NestedPair(10, 20.0, 30.0);
    else
        return FlatTriple(1.5, 2.5, 3.5);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // NestedPair: (10, 20.0), 30.0
    var a = makeCompute(id);
    outputBuffer[0] = a.first();
    // CHECK: 10.0
    outputBuffer[1] = a.second();
    // CHECK: 20.0
    outputBuffer[2] = a.third();
    // CHECK: 30.0

    // FlatTriple: 1.5, 2.5, 3.5
    var b = makeCompute(id + 1);
    outputBuffer[3] = b.first();
    // CHECK: 1.5
    outputBuffer[4] = b.second();
    // CHECK: 2.5
    outputBuffer[5] = b.third();
    // CHECK: 3.5
}
