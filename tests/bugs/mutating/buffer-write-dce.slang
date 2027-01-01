//TEST:COMPARE_COMPUTE(targets=all):

// Confirm that calling a mutating method to write to a buffer location doesn't
// get DCE'd.

struct C
{
    var a : int;
    [mutating]
    func set(val : int)
    {
        a = val;
    }
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out, name outputBuffer
param outputBuffer : RWStructuredBuffer<C>;
func writeOutput(tid : int)
{
    outputBuffer[tid].set(1);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    writeOutput(tid);
}
