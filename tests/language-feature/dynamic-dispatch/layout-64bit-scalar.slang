// 64-bit scalar types (double, int64_t, uint64_t) are marshalled into
// AnyValue as two consecutive uint32 fields with 8-byte alignment.
// This test verifies that the split-and-reconstruct preserves values
// correctly through dynamic dispatch.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature double,int64

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[0 1 2], stride=4):name=kindBuffer
param kindBuffer : StructuredBuffer<int>;

interface IValue
{
    func asFloat() -> float;
    func lowBits() -> int;
    func highBits() -> int;
}

struct DoubleImpl : IValue
{
    var val : double;

    func asFloat() -> float { return float(val); }
    func lowBits() -> int { return int(int64_t(val) & 0xFFFFFFFF); }
    func highBits() -> int { return int(int64_t(val) >> 32); }
}

struct Int64Impl : IValue
{
    var val : int64_t;

    func asFloat() -> float { return float(val); }
    func lowBits() -> int { return int(val & 0xFFFFFFFF); }
    func highBits() -> int { return int(val >> 32); }
}

struct Uint64Impl : IValue
{
    var val : uint64_t;

    func asFloat() -> float { return float(val); }
    func lowBits() -> int { return int(val & 0xFFFFFFFF); }
    func highBits() -> int { return int(val >> 32); }
}

func makeValue(kind : int) -> IValue
{
    if (kind == 0)
    {
        var d : DoubleImpl;
        d.val = 3.25;
        return d;
    }
    if (kind == 1)
    {
        var i : Int64Impl;
        i.val = -42;
        return i;
    }
    var u : Uint64Impl;
    u.val = (uint64_t(5) << 32) | uint64_t(99);
    return u;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var dbl : IValue = makeValue(kindBuffer[0]);
    // CHECK: 3.25
    outputBuffer[0] = dbl.asFloat();
    // CHECK: 3
    outputBuffer[1] = dbl.lowBits();

    var i64 : IValue = makeValue(kindBuffer[1]);
    // CHECK: -42.0
    outputBuffer[2] = i64.asFloat();
    // -42 & 0xFFFFFFFF = -42 (lower 32 bits preserved)
    // CHECK: -42
    outputBuffer[3] = i64.lowBits();
    // -42 >> 32 = -1 (sign extension)
    // CHECK: -1
    outputBuffer[4] = i64.highBits();

    var u64 : IValue = makeValue(kindBuffer[2]);
    // (5 << 32) | 99: lowBits = 99
    // CHECK: 99
    outputBuffer[5] = u64.lowBits();
    // highBits = 5 (non-zero upper word proves no 32-bit truncation)
    // CHECK: 5
    outputBuffer[6] = u64.highBits();
}
