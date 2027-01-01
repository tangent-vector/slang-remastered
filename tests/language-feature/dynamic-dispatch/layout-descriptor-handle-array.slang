// An array of DescriptorHandle fields inside an interface implementation
// tests that the AnyValue marshalling code correctly iterates array elements,
// packing each handle independently at consecutive offsets.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature bindless

interface IIndexedSource
{
    func getFromFirst(index : int) -> float;
    func getFromSecond(index : int) -> float;
}

struct ArrayHandleSource : IIndexedSource
{
    var handles : StructuredBuffer<float>.Handle[2];

    func getFromFirst(index : int) -> float { return handles[0][index]; }
    func getFromSecond(index : int) -> float { return handles[1][index]; }
}

struct FlatSource : IIndexedSource
{
    var a : float;
    var b : float;

    func getFromFirst(index : int) -> float { return a; }
    func getFromSecond(index : int) -> float { return b; }
}

func makeIndexedSource(
    kind : int,
    first : StructuredBuffer<float>.Handle,
    second : StructuredBuffer<float>.Handle) -> IIndexedSource
{
    if (kind == 0)
    {
        var ahs : ArrayHandleSource;
        ahs.handles[0] = first;
        ahs.handles[1] = second;
        return ahs;
    }
    var fs : FlatSource;
    fs.a = 5.0;
    fs.b = 7.0;
    return fs;
}

//TEST_INPUT:ubuffer(data=[100.0 200.0], stride=4):name=firstBuf
param firstBuf : StructuredBuffer<float>.Handle;

//TEST_INPUT:ubuffer(data=[300.0 400.0], stride=4):name=secondBuf
param secondBuf : StructuredBuffer<float>.Handle;

//TEST_INPUT:ubuffer(data=[0 1], stride=4):name=kindBuffer
param kindBuffer : StructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var arraySrc : IIndexedSource = makeIndexedSource(kindBuffer[0], firstBuf, secondBuf);

    // CHECK: 100.0
    outputBuffer[0] = arraySrc.getFromFirst(0);
    // CHECK: 200.0
    outputBuffer[1] = arraySrc.getFromFirst(1);
    // CHECK: 300.0
    outputBuffer[2] = arraySrc.getFromSecond(0);
    // CHECK: 400.0
    outputBuffer[3] = arraySrc.getFromSecond(1);

    var flatSrc : IIndexedSource = makeIndexedSource(kindBuffer[1], firstBuf, secondBuf);

    // CHECK: 5.0
    outputBuffer[4] = flatSrc.getFromFirst(0);
    // CHECK: 7.0
    outputBuffer[5] = flatSrc.getFromSecond(0);
}
