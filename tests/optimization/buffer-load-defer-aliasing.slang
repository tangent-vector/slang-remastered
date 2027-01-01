//TEST:SIMPLE(filecheck=SPV): -target spirv

// Test that we are not deferring buffer loads due to potential aliasing writes.

struct Bottom
{
    var bigArray : float[1024];

    func bottomGetValue(index : int) -> float
    {
        // this write may cause data stored at gRoot to be modified,
        // thus bigArray[index] may be different from what it was before the call to
        // bottomGetValue. So we should not defer loading bigArray until after this write.
        *gOther = 100; 

        // We should return the value from bigArray from a previously loaded value of `this`.
        return bigArray[index];
    }
}

struct Root
{
    var bottom1 : Bottom;
    var bottom2 : Bottom;
}

param gRoot : Root*;
param gOther : int*;

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point compute_main([SystemValue("DispatchThreadID")] tid : uint3)
{
    // SPV: OpLoad %Bottom_natural
    outputBuffer[0] = gRoot.bottom1.bottomGetValue(0);
}
