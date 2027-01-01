// Tuple<T1, T2> as a field in interface implementations. Tuples are
// lowered to structs before AnyValue marshalling, so this verifies
// the lowering + packing pipeline for concrete-typed tuple fields.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IData
{
    func sum() -> float;
    func product() -> float;
}

struct PairData : IData
{
    var pair : Tuple<float, int>;

    init(f : float, i : int)
    {
        pair = makeTuple(f, i);
    }

    func sum() -> float { return pair._0 + float(pair._1); }
    func product() -> float { return pair._0 * float(pair._1); }
}

struct TripleData : IData
{
    var triple : Tuple<float, float, float>;

    init(a : float, b : float, c : float)
    {
        triple = makeTuple(a, b, c);
    }

    func sum() -> float { return triple._0 + triple._1 + triple._2; }
    func product() -> float { return triple._0 * triple._1 * triple._2; }
}

struct VecTupleData : IData
{
    var data : Tuple<float3, float>;

    init(v : float3, s : float)
    {
        data = makeTuple(v, s);
    }

    func sum() -> float { return data._0.x + data._0.y + data._0.z + data._1; }
    func product() -> float { return data._0.x * data._0.y * data._0.z * data._1; }
}

func makeData(id : int) -> IData
{
    switch (id)
    {
    case 0: return PairData(3.0, 4);
    case 1: return TripleData(2.0, 3.0, 5.0);
    default: return VecTupleData(float3(1.0, 2.0, 3.0), 4.0);
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // PairData: sum = 3.0 + 4.0 = 7.0, product = 3.0 * 4.0 = 12.0
    var a = makeData(id);
    outputBuffer[0] = a.sum();
    // CHECK: 7.0
    outputBuffer[1] = a.product();
    // CHECK: 12.0

    // TripleData: sum = 2+3+5 = 10.0, product = 2*3*5 = 30.0
    var b = makeData(id + 1);
    outputBuffer[2] = b.sum();
    // CHECK: 10.0
    outputBuffer[3] = b.product();
    // CHECK: 30.0

    // VecTupleData: sum = 1+2+3+4 = 10.0, product = 1*2*3*4 = 24.0
    var c = makeData(id + 2);
    outputBuffer[4] = c.sum();
    // CHECK: 10.0
    outputBuffer[5] = c.product();
    // CHECK: 24.0
}
