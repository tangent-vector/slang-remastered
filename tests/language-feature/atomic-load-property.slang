//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
// TODO: Atomics not supported on LLVM yet.

struct AtomicCounter
{
    var sharedNumber : Atomic<uint>;
    property value : uint { [constref] get { return sharedNumber.load(); } }
}

//TEST_INPUT: set gBuffer = ubuffer(data=[10 0 0 0], stride=4)
param gBuffer : RWStructuredBuffer<AtomicCounter>;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 10
    outputBuffer[0] = gBuffer[0].value;
}
