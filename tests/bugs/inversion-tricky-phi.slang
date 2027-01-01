// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3696: infinite loop detected - loop never exits
//TEST:SIMPLE(filecheck=CHECK,no-downstream-validation): -stage compute -entry computeMain -target spirv

// Annoyingly, the reproducer for this doesn't terminate, so just check that we
// succeeded compilation.
// Previously, this would fail in SCCP after loop inversion failed to account
// for condition variables being used in the loop.
// CHECK: computeMain

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] i : uint)
{
    var x : float = 0;
    f(x);
    outputBuffer[i] = x;
}

func f(r : inout float)
{
    r = 0;
    var a : float = 0;
    do {
        do {
            a = a + 1;
            if (a > 0)
                break;
        } while (true);
        r = a;
    } while (true);
}
