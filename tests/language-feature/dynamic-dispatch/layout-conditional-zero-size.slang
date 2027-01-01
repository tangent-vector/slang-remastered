// Conditional<T, false> produces a zero-size field. This verifies that
// AnyValue packing handles a zero-size Conditional alongside other
// concrete fields correctly.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IRecord
{
    func getX() -> float;
    func getY() -> float;
    func getExtra() -> float;
}

struct FullRecord : IRecord
{
    var x : float;
    var extra : Conditional<float3, true>;
    var y : float;

    func getX() -> float { return x; }
    func getY() -> float { return y; }

    func getExtra() -> float
    {
        if (let e = extra.get())
            return e.x + e.y + e.z;
        return -1.0;
    }
}

struct SlimRecord : IRecord
{
    var x : float;
    var noExtra : Conditional<float3, false>;
    var y : float;

    func getX() -> float { return x; }
    func getY() -> float { return y; }

    func getExtra() -> float
    {
        if (let e = noExtra.get())
            return e.x + e.y + e.z;
        return -1.0;
    }
}

func makeRecord(id : int) -> IRecord
{
    if (id == 0)
    {
        var r : FullRecord;
        r.x = 10.0;
        r.extra = float3(1.0, 2.0, 3.0);
        r.y = 20.0;
        return r;
    }
    else
    {
        var r : SlimRecord;
        r.x = 100.0;
        r.y = 200.0;
        return r;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // FullRecord: x=10, extra=(1,2,3), y=20
    var a = makeRecord(id);
    outputBuffer[0] = a.getX();
    // CHECK: 10.0
    outputBuffer[1] = a.getY();
    // CHECK: 20.0
    outputBuffer[2] = a.getExtra();
    // CHECK: 6.0

    // SlimRecord: x=100, noExtra (zero-size), y=200
    var b = makeRecord(id + 1);
    outputBuffer[3] = b.getX();
    // CHECK: 100.0
    outputBuffer[4] = b.getY();
    // CHECK: 200.0
    outputBuffer[5] = b.getExtra();
    // CHECK: -1.0
}
