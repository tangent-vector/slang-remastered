// Mixed bit-width fields exercise all alignment transitions in the
// AnyValue marshalling code: 1-byte (int8_t), 2-byte (half),
// 4-byte (float), and 8-byte (double) boundaries packed together
// in a single interface implementation.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature int16,half,double

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[0 1], stride=4):name=kindBuffer
param kindBuffer : StructuredBuffer<int>;

interface IMixed
{
    func getSum() -> float;
    func getDoubleVal() -> float;
    func getByteFields() -> float;
}

struct MixedImpl : IMixed
{
    var a : int8_t;
    var b : half;
    var c : float;
    var d : double;
    var e : uint8_t;

    func getSum() -> float
    {
        return float(a) + float(b) + c + float(d) + float(e);
    }
    func getDoubleVal() -> float { return float(d); }
    func getByteFields() -> float { return float(a) * 1000.0 + float(e); }
}

struct SimpleImpl : IMixed
{
    var val : float;

    func getSum() -> float { return val; }
    func getDoubleVal() -> float { return val; }
    func getByteFields() -> float { return val; }
}

func makeMixed(kind : int) -> IMixed
{
    if (kind == 0)
    {
        var m : MixedImpl;
        m.a = 1;
        m.b = half(2.0);
        m.c = 3.0;
        m.d = 4.0;
        m.e = 5;
        return m;
    }
    var s : SimpleImpl;
    s.val = 77.0;
    return s;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var mixed : IMixed = makeMixed(kindBuffer[0]);
    // 1 + 2 + 3 + 4 + 5 = 15
    // CHECK: 15.0
    outputBuffer[0] = mixed.getSum();
    // CHECK: 4.0
    outputBuffer[1] = mixed.getDoubleVal();
    // a=1, e=5: 1*1000 + 5 = 1005 (pins down byte-field placement)
    // CHECK: 1005.0
    outputBuffer[2] = mixed.getByteFields();

    var simple : IMixed = makeMixed(kindBuffer[1]);
    // CHECK: 77.0
    outputBuffer[3] = simple.getSum();
    // CHECK: 77.0
    outputBuffer[4] = simple.getDoubleVal();
}
