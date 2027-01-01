//TEST:SIMPLE(filecheck=SPV): -target spirv

// Test that we can defer buffer loads across multiple basic blocks.

struct Bottom
{
    var bigArray : float[1024];

    func bottomGetValue(index : int) -> float
    {
        gSharedVar = 10;

        for (var i : int = 0; i < gUniformVar; ++i)
        {
            // RWStructuredBuffer is considered to not alias with anything else.
            // this write should not prevent deferring loading bigArray.
            gOther[i] = i;
        }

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
param gOther : RWStructuredBuffer<int>;
param gUniformVar : int;
@Group var gSharedVar : int;

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point compute_main([SystemValue("DispatchThreadID")] tid : uint3)
{
    // SPV: OpEntryPoint
    // SPV-NOT: OpLoad %Bottom_natural
    outputBuffer[0] = gRoot.bottom1.bottomGetValue(0);
}
