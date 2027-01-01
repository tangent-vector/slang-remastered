// Multiple DescriptorHandle fields in a single interface implementation test
// that AnyValue packing correctly handles per-handle offsets. Each handle
// occupies 8 bytes (uint2) on non-bindless targets and must be independently
// usable after unpacking through dynamic dispatch.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature bindless

interface IMultiSource
{
    func getA(index : int) -> float;
    func getB(index : int) -> float;
}

struct DualBufferSource : IMultiSource
{
    var bufA : StructuredBuffer<float>.Handle;
    var bufB : StructuredBuffer<float>.Handle;

    func getA(index : int) -> float { return bufA[index]; }
    func getB(index : int) -> float { return bufB[index]; }
}

struct ConstSource : IMultiSource
{
    var valueA : float;
    var valueB : float;

    func getA(index : int) -> float { return valueA; }
    func getB(index : int) -> float { return valueB; }
}

func makeMultiSource(
    kind : int,
    a : StructuredBuffer<float>.Handle,
    b : StructuredBuffer<float>.Handle) -> IMultiSource
{
    if (kind == 0)
    {
        var dbs : DualBufferSource;
        dbs.bufA = a;
        dbs.bufB = b;
        return dbs;
    }
    var cs : ConstSource;
    cs.valueA = 99.0;
    cs.valueB = 77.0;
    return cs;
}

//TEST_INPUT:ubuffer(data=[1.0 2.0 3.0], stride=4):name=bufferA
param bufferA : StructuredBuffer<float>.Handle;

//TEST_INPUT:ubuffer(data=[10.0 20.0 30.0], stride=4):name=bufferB
param bufferB : StructuredBuffer<float>.Handle;

//TEST_INPUT:ubuffer(data=[0 1], stride=4):name=kindBuffer
param kindBuffer : StructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var dualSrc : IMultiSource = makeMultiSource(kindBuffer[0], bufferA, bufferB);

    // CHECK: 1.0
    outputBuffer[0] = dualSrc.getA(0);
    // CHECK: 20.0
    outputBuffer[1] = dualSrc.getB(1);
    // CHECK: 3.0
    outputBuffer[2] = dualSrc.getA(2);

    var constSrc : IMultiSource = makeMultiSource(kindBuffer[1], bufferA, bufferB);

    // CHECK: 99.0
    outputBuffer[3] = constSrc.getA(0);
    // CHECK: 77.0
    outputBuffer[4] = constSrc.getB(0);
    // CHECK: 99.0
    outputBuffer[5] = constSrc.getA(1);
}
