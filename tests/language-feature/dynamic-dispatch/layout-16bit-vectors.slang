// Vectors of 16-bit types pack two elements per uint32 field in AnyValue.
// A half4 occupies 2 uint32 fields; a vector<uint16_t, 3> uses 2 uint32
// fields with the second half-utilized. This tests the 2-byte alignment
// logic with different element counts.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature int16,half

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[0 1 2], stride=4):name=kindBuffer
param kindBuffer : StructuredBuffer<int>;

interface I16BitVec
{
    func getSum() -> float;
    func getFirst() -> float;
}

struct Half4Impl : I16BitVec
{
    var vals : half4;

    func getSum() -> float
    {
        return float(vals[0]) + float(vals[1]) + float(vals[2]) + float(vals[3]);
    }
    func getFirst() -> float { return float(vals[0]); }
}

struct Int16_2Impl : I16BitVec
{
    var vals : int16_t2;

    func getSum() -> float
    {
        return float(vals[0]) + float(vals[1]);
    }
    func getFirst() -> float { return float(vals[0]); }
}

struct Uint16_3Impl : I16BitVec
{
    var vals : vector<uint16_t, 3>;

    func getSum() -> float
    {
        return float(vals[0]) + float(vals[1]) + float(vals[2]);
    }
    func getFirst() -> float { return float(vals[0]); }
}

func make16BitVec(kind : int) -> I16BitVec
{
    if (kind == 0)
    {
        var h : Half4Impl;
        h.vals = half4(half(1.5), half(2.5), half(3.5), half(4.5));
        return h;
    }
    if (kind == 1)
    {
        var i : Int16_2Impl;
        i.vals = int16_t2(int16_t(-10), int16_t(20));
        return i;
    }
    var u : Uint16_3Impl;
    u.vals = vector<uint16_t, 3>(uint16_t(100), uint16_t(200), uint16_t(300));
    return u;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var h4 : I16BitVec = make16BitVec(kindBuffer[0]);
    // 1.5 + 2.5 + 3.5 + 4.5 = 12.0
    // CHECK: 12.0
    outputBuffer[0] = h4.getSum();
    // CHECK: 1.5
    outputBuffer[1] = h4.getFirst();

    var i2 : I16BitVec = make16BitVec(kindBuffer[1]);
    // -10 + 20 = 10
    // CHECK: 10.0
    outputBuffer[2] = i2.getSum();
    // CHECK: -10.0
    outputBuffer[3] = i2.getFirst();

    var u3 : I16BitVec = make16BitVec(kindBuffer[2]);
    // 100 + 200 + 300 = 600
    // CHECK: 600.0
    outputBuffer[4] = u3.getSum();
    // CHECK: 100.0
    outputBuffer[5] = u3.getFirst();

    // Re-read half4 to verify no corruption
    var h4b : I16BitVec = make16BitVec(kindBuffer[0]);
    // CHECK: 12.0
    outputBuffer[6] = h4b.getSum();
}
