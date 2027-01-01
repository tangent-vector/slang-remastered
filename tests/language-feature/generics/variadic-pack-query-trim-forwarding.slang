//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct CountHolder<let N : int>
{
    static func get() -> int { return N; }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // CHECK: 2
    outputBuffer[0] = CountHolder<countof(__trimFirst(Tuple<int, float, bool>))>.get();

    // CHECK: 0
    outputBuffer[1] = CountHolder<countof(__trimFirst(Tuple<int>))>.get();
}
