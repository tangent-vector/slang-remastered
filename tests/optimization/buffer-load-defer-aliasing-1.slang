//TEST:SIMPLE(filecheck=SPV): -target spirv

// Test that we can defer buffer loads by ruling out potential aliasing writes.

struct Bottom
{
    var bigArray : float[1024];

    func bottomGetValue(index : int) -> float
    {
        // RWStructuredBuffer is considered to not alias with anything else.
        // this write should not prevent deferring loading bigArray.
        gOther[0] = 100;
        // this write should not prevent deferring loading bigArray.
        gSharedVar = 1;
        // this write should not prevent deferring loading bigArray.
        gStaticVar = 2;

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
@Strand var gStaticVar : int;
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
