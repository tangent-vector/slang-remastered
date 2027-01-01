// Vectors of 8-bit types are packed via bitfield insert into uint32 fields.
// A vector<int8_t, 4> fills exactly one uint32; a vector<int8_t, 3> uses
// 3 bytes leaving 1 byte unused. This tests the intraFieldOffset
// arithmetic in AnyValue marshalling for sub-byte-aligned elements.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature int16

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 1 2], stride=4):name=kindBuffer
param kindBuffer : StructuredBuffer<int>;

interface I8BitVec
{
    func getSum() -> int;
    func getFirst() -> int;
}

struct Vec4i8Impl : I8BitVec
{
    var vals : vector<int8_t, 4>;

    func getSum() -> int
    {
        return int(vals[0]) + int(vals[1]) + int(vals[2]) + int(vals[3]);
    }
    func getFirst() -> int { return int(vals[0]); }
}

struct Vec2u8Impl : I8BitVec
{
    var vals : vector<uint8_t, 2>;

    func getSum() -> int
    {
        return int(vals[0]) + int(vals[1]);
    }
    func getFirst() -> int { return int(vals[0]); }
}

struct Vec3i8Impl : I8BitVec
{
    var vals : vector<int8_t, 3>;

    func getSum() -> int
    {
        return int(vals[0]) + int(vals[1]) + int(vals[2]);
    }
    func getFirst() -> int { return int(vals[0]); }
}

func make8BitVec(kind : int) -> I8BitVec
{
    if (kind == 0)
    {
        var v : Vec4i8Impl;
        v.vals = vector<int8_t, 4>(int8_t(10), int8_t(20), int8_t(30), int8_t(40));
        return v;
    }
    if (kind == 1)
    {
        var v : Vec2u8Impl;
        v.vals = vector<uint8_t, 2>(uint8_t(100), uint8_t(200));
        return v;
    }
    var v : Vec3i8Impl;
    v.vals = vector<int8_t, 3>(int8_t(-1), int8_t(-2), int8_t(-3));
    return v;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var v4 : I8BitVec = make8BitVec(kindBuffer[0]);
    // 10 + 20 + 30 + 40 = 100
    // CHECK: 100
    outputBuffer[0] = v4.getSum();
    // CHECK: 10
    outputBuffer[1] = v4.getFirst();

    var v2 : I8BitVec = make8BitVec(kindBuffer[1]);
    // 100 + 200 = 300
    // CHECK: 300
    outputBuffer[2] = v2.getSum();
    // CHECK: 100
    outputBuffer[3] = v2.getFirst();

    var v3 : I8BitVec = make8BitVec(kindBuffer[2]);
    // (-1) + (-2) + (-3) = -6
    // CHECK: -6
    outputBuffer[4] = v3.getSum();
    // CHECK: -1
    outputBuffer[5] = v3.getFirst();

    // Re-read vec4 to verify no corruption from smaller vector impls
    var v4b : I8BitVec = make8BitVec(kindBuffer[0]);
    // CHECK: 100
    outputBuffer[6] = v4b.getSum();
}
