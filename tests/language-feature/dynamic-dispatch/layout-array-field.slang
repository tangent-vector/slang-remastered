// Fixed-size array fields in interface implementations must be packed
// element-by-element into AnyValue storage. This tests that the marshalling
// correctly handles arrays of scalars with different element counts and types.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IData
{
    func sum() -> float;
    func element(i : int) -> float;
}

struct FloatArray : IData
{
    var data : float[4];

    func sum() -> float
    {
        var s : float = 0.0;
        for (var i : int = 0; i < 4; i++)
            s += data[i];
        return s;
    }

    func element(i : int) -> float { return data[i]; }
}

struct IntPair : IData
{
    var ids : int[2];
    var scale : float;

    func sum() -> float
    {
        return float(ids[0] + ids[1]) * scale;
    }

    func element(i : int) -> float { return float(ids[i]) * scale; }
}

func makeData(id : int) -> IData
{
    if (id == 0)
    {
        var a : FloatArray;
        a.data[0] = 1.0;
        a.data[1] = 2.0;
        a.data[2] = 3.0;
        a.data[3] = 4.0;
        return a;
    }
    else
    {
        var p : IntPair;
        p.ids[0] = 10;
        p.ids[1] = 20;
        p.scale = 0.5;
        return p;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    var a = makeData(id);
    outputBuffer[0] = a.sum();
    // CHECK: 10.0
    outputBuffer[1] = a.element(0);
    // CHECK: 1.0
    outputBuffer[2] = a.element(2);
    // CHECK: 3.0

    var b = makeData(id + 1);
    outputBuffer[3] = b.sum();
    // CHECK: 15.0
    outputBuffer[4] = b.element(0);
    // CHECK: 5.0
    outputBuffer[5] = b.element(1);
    // CHECK: 10.0

    // Verify the boxed value survives interface assignment/copy
    var c = makeData(id);
    var d = c;
    outputBuffer[6] = d.sum();
    // CHECK: 10.0
    outputBuffer[7] = d.element(3);
    // CHECK: 4.0
}
