// Vectors of 64-bit types are marshalled element-by-element, with each
// element requiring 8-byte alignment. A double2 occupies 4 uint32 fields
// in the AnyValue buffer.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature double,int64

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[0 1], stride=4):name=kindBuffer
param kindBuffer : StructuredBuffer<int>;

interface IVec
{
    func getX() -> float;
    func getY() -> float;
}

struct Double2Impl : IVec
{
    var val : double2;

    func getX() -> float { return float(val.x); }
    func getY() -> float { return float(val.y); }
}

struct Int64_2Impl : IVec
{
    var val : vector<int64_t, 2>;

    func getX() -> float { return float(val.x); }
    func getY() -> float { return float(val.y); }
}

func makeVec(kind : int) -> IVec
{
    if (kind == 0)
    {
        var d : Double2Impl;
        d.val = double2(1.5, 2.75);
        return d;
    }
    var i : Int64_2Impl;
    i.val = vector<int64_t, 2>(-10, 20);
    return i;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var dblVec : IVec = makeVec(kindBuffer[0]);
    // CHECK: 1.5
    outputBuffer[0] = dblVec.getX();
    // CHECK: 2.75
    outputBuffer[1] = dblVec.getY();

    var i64Vec : IVec = makeVec(kindBuffer[1]);
    // CHECK: -10.0
    outputBuffer[2] = i64Vec.getX();
    // CHECK: 20.0
    outputBuffer[3] = i64Vec.getY();

    // Cross-check: re-read double impl to verify no stale data
    var dbl2 : IVec = makeVec(kindBuffer[0]);
    // CHECK: 1.5
    outputBuffer[4] = dbl2.getX();
    // CHECK: 2.75
    outputBuffer[5] = dbl2.getY();
}
