// type-legalize-global-with-init.slang
//
// Confirm that type legalization can handle a global constant
// with a resource type or a type that recursively contains
// resources.
//
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):
//
//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[1 2 3 4 5 6 7 8], stride=4):name=inputBuffer
param inputBuffer : RWStructuredBuffer<uint>;

@Compile let gBuffer : RWStructuredBuffer<uint> = inputBuffer;

struct Stuff
{
    init(a1 : RWStructuredBuffer<uint>, b2 : RWStructuredBuffer<uint>)
    {
        a = a1;
        b = b2;
    }

    var a : RWStructuredBuffer<uint>;
    var b : RWStructuredBuffer<uint>;
}

@Compile let gStuff : Stuff = Stuff( inputBuffer, inputBuffer );

func test(x : uint) -> uint
{
    return gBuffer[x]
        + gStuff.a[x + 1] * 16
        + gStuff.b[x + 2] * 256;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let tid = dispatchThreadID.x;
    let inVal = tid;
    let outVal = test(inVal);
    outputBuffer[tid] = outVal;
    // CHECK: 321
    // CHECK: 432
    // CHECK: 543
    // CHECK: 654
}
