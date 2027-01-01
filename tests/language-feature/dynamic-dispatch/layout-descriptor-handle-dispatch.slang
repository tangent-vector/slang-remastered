// DescriptorHandle<T> fields in interface implementations are marshalled
// into AnyValue as uint2 (non-bindless) or native handle (bindless).
// This test verifies that a DescriptorHandle survives AnyValue packing
// through dynamic dispatch and remains usable for buffer access.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature bindless

interface IDataSource
{
    func getValue(index : int) -> float;
}

struct BufferSource : IDataSource
{
    var dataHandle : StructuredBuffer<float>.Handle;
    var offset : float;

    func getValue(index : int) -> float
    {
        return dataHandle[index] + offset;
    }
}

struct ConstSource : IDataSource
{
    var value : float;

    func getValue(index : int) -> float
    {
        return value;
    }
}

func makeSource(
    kind : int,
    handle : StructuredBuffer<float>.Handle) -> IDataSource
{
    if (kind == 0)
    {
        var bs : BufferSource;
        bs.dataHandle = handle;
        bs.offset = 100.0;
        return bs;
    }
    var cs : ConstSource;
    cs.value = 42.0;
    return cs;
}

//TEST_INPUT:ubuffer(data=[10.0 20.0 30.0 40.0], stride=4):name=dataBuffer
param dataBuffer : StructuredBuffer<float>.Handle;

//TEST_INPUT:ubuffer(data=[0 1], stride=4):name=kindBuffer
param kindBuffer : StructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var bufSrc : IDataSource = makeSource(kindBuffer[0], dataBuffer);

    // CHECK: 110.0
    outputBuffer[0] = bufSrc.getValue(0);
    // CHECK: 120.0
    outputBuffer[1] = bufSrc.getValue(1);

    var constSrc : IDataSource = makeSource(kindBuffer[1], dataBuffer);

    // CHECK: 42.0
    outputBuffer[2] = constSrc.getValue(0);
    // CHECK: 42.0
    outputBuffer[3] = constSrc.getValue(1);
}
